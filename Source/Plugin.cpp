#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Chain.h"
#include <BinaryData.h>

using APVTS = juce::AudioProcessorValueTreeState;
using namespace chain;

static juce::String pid (int fx, const char* what) { return juce::String (ids[fx]) + "_" + what; }

static APVTS::ParameterLayout layout()
{
    APVTS::ParameterLayout l;
    juce::StringArray src;
    for (auto* s : sources) src.add (s);
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "source", 1 }, "Source", src, 0));

    for (int i = 0; i < numFx; ++i)
    {
        const juce::String n (names[i]);
        l.add (std::make_unique<juce::AudioParameterBool>  (juce::ParameterID { pid (i, "on"), 1 }, n + " On", false));
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { pid (i, "a"), 1 }, n + " " + knobA[i], 0.0f, 1.0f, i == eq ? 0.5f : 0.25f));
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { pid (i, "b"), 1 }, n + " " + knobB[i], 0.0f, 1.0f, i == eq ? 0.5f : 0.25f));
    }
    return l;
}

class ViciousProcessor : public juce::AudioProcessor
{
public:
    ViciousProcessor()
        : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo())
                                           .withOutput ("Out", juce::AudioChannelSet::stereo())),
          state (*this, nullptr, "ViciousLogic", layout())
    {
        for (int i = 0; i < numFx; ++i)
        {
            on[i] = state.getRawParameterValue (pid (i, "on"));
            a[i]  = state.getRawParameterValue (pid (i, "a"));
            b[i]  = state.getRawParameterValue (pid (i, "b"));
        }
    }

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto out = l.getMainOutputChannelSet();
        return out == l.getMainInputChannelSet()
            && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
    }

    void prepareToPlay (double sr, int block) override
    {
        rate = sr;
        const juce::dsp::ProcessSpec spec { sr, (juce::uint32) block, (juce::uint32) getTotalNumOutputChannels() };
        low.prepare (spec);  high.prepare (spec);
        compressor.prepare (spec); chorusFx.prepare (spec); phaserFx.prepare (spec);
        line.setMaximumDelayInSamples ((int) (sr * 1.0));
        line.prepare (spec);
        verb.setSampleRate (sr);
        limit.prepare (spec);
        delaySamples.reset (sr, 0.1);
        delaySamples.setCurrentAndTargetValue (timeFor (a[delay]->load()));
        verb.reset();
    }
    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;
        juce::dsp::AudioBlock<float> block (buf);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        const int channels = buf.getNumChannels(), samples = buf.getNumSamples();
        auto isOn = [this] (int i) { return on[i]->load() > 0.5f; };
        auto A    = [this] (int i) { return a[i]->load(); };
        auto B    = [this] (int i) { return b[i]->load(); };
        auto db   = [] (float v) { return juce::Decibels::decibelsToGain (v); };

        if (isOn (eq))
        {
            // ArrayCoefficients: no heap allocation on the audio thread
            using C = juce::dsp::IIR::ArrayCoefficients<float>;
            *low.state  = C::makeLowShelf  (rate, 150.0f,  0.7f, db ((A (eq) - 0.5f) * 16.0f));
            *high.state = C::makeHighShelf (rate, 6000.0f, 0.7f, db ((B (eq) - 0.5f) * 16.0f));
            low.process (ctx); high.process (ctx);
        }
        if (isOn (comp))
        {
            compressor.setThreshold (-6.0f - A (comp) * 30.0f);
            compressor.setRatio (1.5f + A (comp) * 4.5f);
            compressor.setAttack (1.0f + B (comp) * 49.0f);
            compressor.setRelease (120.0f);
            compressor.process (ctx);
            buf.applyGain (db (A (comp) * 8.0f));
        }
        if (isOn (sat))
        {
            const float drive = 1.0f + A (sat) * 8.0f, mix = B (sat), norm = 1.0f / std::tanh (drive);
            for (int c = 0; c < channels; ++c)
            {
                auto* d = buf.getWritePointer (c);
                for (int n = 0; n < samples; ++n)
                    d[n] += mix * (std::tanh (d[n] * drive) * norm - d[n]);
            }
        }
        if (isOn (chorus))
        {
            chorusFx.setRate (0.1f + A (chorus) * 3.0f);
            chorusFx.setDepth (0.25f);
            chorusFx.setCentreDelay (8.0f);
            chorusFx.setFeedback (0.0f);
            chorusFx.setMix (B (chorus));
            chorusFx.process (ctx);
        }
        if (isOn (phaser))
        {
            phaserFx.setRate (0.05f + A (phaser) * 2.0f);
            phaserFx.setDepth (0.6f);
            phaserFx.setCentreFrequency (900.0f);
            phaserFx.setFeedback (0.3f);
            phaserFx.setMix (B (phaser));
            phaserFx.process (ctx);
        }
        if (isOn (delay))
        {
            delaySamples.setTargetValue (timeFor (A (delay)));
            const float mix = B (delay);
            for (int n = 0; n < samples; ++n)
            {
                const float t = delaySamples.getNextValue();
                for (int c = 0; c < channels; ++c)
                {
                    auto* d = buf.getWritePointer (c);
                    const float wet = line.popSample (c, t);
                    line.pushSample (c, d[n] + wet * 0.35f);
                    d[n] += wet * mix;
                }
            }
        }
        if (isOn (reverb))
        {
            juce::Reverb::Parameters p;
            p.roomSize = A (reverb); p.damping = 0.5f; p.width = 1.0f;
            p.wetLevel = B (reverb) * 0.5f; p.dryLevel = (1.0f - B (reverb) * 0.5f) * 0.5f;
            verb.setParameters (p);
            if (channels > 1) verb.processStereo (buf.getWritePointer (0), buf.getWritePointer (1), samples);
            else              verb.processMono (buf.getWritePointer (0), samples);
        }
        if (isOn (limiter))
        {
            buf.applyGain (db (A (limiter) * 12.0f));
            limit.setThreshold (-1.0f);
            limit.setRelease (20.0f + B (limiter) * 280.0f);
            limit.process (ctx);
            buf.applyGain (db (-1.0f));
        }
    }

    // Message thread only
    void roll (int i)
    {
        const auto& r = rules[(int) state.getRawParameterValue ("source")->load()][i];
        const bool use = rng.nextFloat() < r.chance;
        set (pid (i, "on"), use ? 1.0f : 0.0f);
        if (use)
        {
            set (pid (i, "a"), juce::jmap (rng.nextFloat(), r.aMin, r.aMax));
            set (pid (i, "b"), juce::jmap (rng.nextFloat(), r.bMin, r.bMax));
        }
    }
    void generate() { for (int i = 0; i < numFx; ++i) if (! locked (i)) roll (i); }
    bool locked (int i) const       { return (bool) state.state.getProperty (pid (i, "lock"), false); }
    void setLocked (int i, bool v)  { state.state.setProperty (pid (i, "lock"), v, nullptr); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Vicious Logic"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& out) override
    {
        if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, out);
    }
    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size)) load (*xml);
    }
    void load (const juce::XmlElement& xml)
    {
        if (xml.hasTagName (state.state.getType())) state.replaceState (juce::ValueTree::fromXml (xml));
    }

    APVTS state;

private:
    float timeFor (float v) const { return (float) (rate * (0.06 + v * 0.69)); }
    void set (const juce::String& id, float v)
    {
        auto* p = state.getParameter (id);
        p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture();
    }

    std::atomic<float>* on[numFx]; std::atomic<float>* a[numFx]; std::atomic<float>* b[numFx];
    double rate = 44100.0;
    juce::Random rng;
    using Shelf = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>>;
    Shelf low, high;
    juce::dsp::Compressor<float> compressor;
    juce::dsp::Chorus<float> chorusFx;
    juce::dsp::Phaser<float> phaserFx;
    juce::dsp::DelayLine<float> line;
    juce::SmoothedValue<float> delaySamples;
    juce::Reverb verb;
    juce::dsp::Limiter<float> limit;
};

class ViciousEditor : public juce::AudioProcessorEditor
{
public:
    explicit ViciousEditor (ViciousProcessor& p) : AudioProcessorEditor (p), proc (p)
    {
        logo = juce::ImageCache::getFromMemory (BinaryData::logo_plugin_png, BinaryData::logo_plugin_pngSize);
        look.setColourScheme (juce::LookAndFeel_V4::getMidnightColourScheme());
        look.setColour (juce::Slider::rotarySliderFillColourId, red);
        look.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff2a1418));
        look.setColour (juce::Slider::thumbColourId, silver);
        look.setColour (juce::ToggleButton::tickColourId, red);
        look.setColour (juce::ToggleButton::tickDisabledColourId, silver);
        look.setColour (juce::ToggleButton::textColourId, silver);
        look.setColour (juce::Label::textColourId, silver);
        look.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1c0e12));
        look.setColour (juce::TextButton::textColourOffId, silver);
        look.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1c0e12));
        look.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff4a121a));
        look.setColour (juce::ComboBox::textColourId, silver);
        look.setColour (juce::ComboBox::arrowColourId, red);
        setLookAndFeel (&look);
        generate.setColour (juce::TextButton::buttonColourId, red);
        generate.setColour (juce::TextButton::textColourOffId, juce::Colours::white);

        for (int i = 0; i < numSources; ++i) source.addItem (sources[i], i + 1);
        sourceLink = std::make_unique<APVTS::ComboBoxAttachment> (proc.state, "source", source);
        generate.onClick = [this] { proc.generate(); };
        save.onClick = [this] { choose (true); };
        open.onClick = [this] { choose (false); };
        for (auto* c : std::initializer_list<juce::Component*> { &source, &generate, &save, &open }) addAndMakeVisible (c);

        for (int i = 0; i < numFx; ++i)
        {
            auto& s = strips[i];
            s.on.setButtonText (names[i]);
            s.onLink = std::make_unique<APVTS::ButtonAttachment> (proc.state, pid (i, "on"), s.on);
            const char* labels[2] = { knobA[i], knobB[i] };
            for (int k = 0; k < 2; ++k)
            {
                s.knob[k].setSliderStyle (juce::Slider::RotaryVerticalDrag);
                s.knob[k].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
                s.link[k] = std::make_unique<APVTS::SliderAttachment> (proc.state, pid (i, k == 0 ? "a" : "b"), s.knob[k]);
                s.label[k].setText (labels[k], juce::dontSendNotification);
                s.label[k].setJustificationType (juce::Justification::centred);
                addAndMakeVisible (s.knob[k]); addAndMakeVisible (s.label[k]);
            }
            s.lock.setButtonText ("Lock");
            s.lock.setToggleState (proc.locked (i), juce::dontSendNotification);
            s.lock.onClick = [this, i] { proc.setLocked (i, strips[i].lock.getToggleState()); };
            s.reroll.setButtonText ("Reroll");
            s.reroll.onClick = [this, i] { if (! proc.locked (i)) proc.roll (i); };
            addAndMakeVisible (s.on); addAndMakeVisible (s.lock); addAndMakeVisible (s.reroll);
        }
        setSize (760, 592);
    }
    ~ViciousEditor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a0a0f), 0.0f, 0.0f, juce::Colour (0xff070405), 0.0f, (float) getHeight(), false));
        g.fillAll();
        if (logo.isValid())
            g.drawImage (logo, juce::Rectangle<float> (10.0f, 6.0f, 306.0f, 112.0f), juce::RectanglePlacement::centred);
        g.setColour (red.withAlpha (0.6f));
        g.fillRect (12.0f, 122.0f, (float) getWidth() - 24.0f, 1.5f);
        g.setColour (juce::Colour (0xff4a121a));
        for (int i = 0; i < numFx; ++i) g.drawRoundedRectangle (cell (i).toFloat(), 8.0f, 1.0f);
    }

    void resized() override
    {
        source.setBounds (330, 20, 170, 34);
        generate.setBounds (510, 20, 234, 34);
        save.setBounds (330, 68, 205, 34);
        open.setBounds (545, 68, 199, 34);
        for (int i = 0; i < numFx; ++i)
        {
            auto r = cell (i).reduced (8);
            auto& s = strips[i];
            s.on.setBounds (r.removeFromTop (26));
            auto bottom = r.removeFromBottom (28);
            s.lock.setBounds (bottom.removeFromLeft (70));
            s.reroll.setBounds (bottom);
            const int half = r.getWidth() / 2;
            for (int k = 0; k < 2; ++k)
            {
                auto col = r.removeFromLeft (half);
                s.label[k].setBounds (col.removeFromBottom (22));
                s.knob[k].setBounds (col);
            }
        }
    }

private:
    juce::Rectangle<int> cell (int i) const { return { 12 + (i % 4) * 186, 130 + (i / 4) * 228, 178, 220 }; }

    void choose (bool saving)
    {
        chooser = std::make_unique<juce::FileChooser> (saving ? "Save preset" : "Load preset",
            juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.vicious");
        const int chooserFlags = juce::FileBrowserComponent::canSelectFiles
            | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                      : juce::FileBrowserComponent::openMode);
        juce::Component::SafePointer<ViciousEditor> safe (this);
        chooser->launchAsync (chooserFlags, [safe, saving] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (safe == nullptr || f == juce::File()) return;
            if (saving)
            {
                if (auto xml = safe->proc.state.copyState().createXml()) xml->writeTo (f.withFileExtension ("vicious"));
            }
            else if (auto xml = juce::parseXML (f))
            {
                safe->proc.load (*xml);
                for (int i = 0; i < numFx; ++i)
                    safe->strips[i].lock.setToggleState (safe->proc.locked (i), juce::dontSendNotification);
            }
        });
    }

    struct Strip
    {
        juce::ToggleButton on, lock;
        juce::TextButton reroll;
        juce::Slider knob[2];
        juce::Label label[2];
        std::unique_ptr<APVTS::ButtonAttachment> onLink;
        std::unique_ptr<APVTS::SliderAttachment> link[2];
    };

    ViciousProcessor& proc;
    const juce::Colour red { 0xffc3101e }, silver { 0xffd8dade };
    juce::Image logo;
    juce::LookAndFeel_V4 look;
    juce::ComboBox source;
    juce::TextButton generate { "GENERATE" }, save { "Save" }, open { "Load" };
    Strip strips[numFx];
    std::unique_ptr<APVTS::ComboBoxAttachment> sourceLink;
    std::unique_ptr<juce::FileChooser> chooser;
};

juce::AudioProcessorEditor* ViciousProcessor::createEditor() { return new ViciousEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ViciousProcessor(); }
