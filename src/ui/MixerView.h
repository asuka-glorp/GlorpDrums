/*
    MixerView.h - Clean per-mic balance & output bus routing console for GlorpDrums.
    Plays raw unprocessed samples with per-mic Volume, Pan, Mute, Solo, Phase (Ø),
    and 16-bus DAW Output Routing.
*/

#pragma once

#include "ChannelFX.h"
#include "PluginProcessor.h"
#include "Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace glorp
{

class MixerView
    : public juce::Component
    , private juce::Timer
{
  public:
    explicit MixerView(PluginProcessor &processor);
    ~MixerView() override;

    void paint(juce::Graphics &g) override;
    void resized() override;

    void refreshChannels();
    void resetAllToUnity();
    void closePopups() {}
    void setTheme(const Theme &newTheme);

  private:
    void timerCallback() override;

    PluginProcessor &processor;
    Theme theme = Theme::sketch();

    //==========================================================================
    // UI Helpers & Custom Buttons
    //==========================================================================
    class HandButton : public juce::Button
    {
      public:
        HandButton(const juce::String &name, bool isToggle = false);
        void paintButton(juce::Graphics &g, bool isHover, bool isDown) override;
        void setActive(bool a)
        {
            active = a;
            repaint();
        }
        bool getActive() const noexcept { return active; }
        void setTheme(const Theme &t)
        {
            theme = t;
            repaint();
        }
        juce::Colour activeColour = juce::Colour(0xfff1c40f);

      private:
        bool isToggle_ = false;
        bool active = false;
        Theme theme = Theme::sketch();
    };

    //==========================================================================
    // Individual Channel Strip Component (Raw Mic Balance + Bus Routing)
    //==========================================================================
    class ChannelStripComponent : public juce::Component
    {
      public:
        ChannelStripComponent(MixerView &owner, PluginProcessor &processor, int channelIndex);

        void paint(juce::Graphics &g) override;
        void resized() override;
        void mouseDown(const juce::MouseEvent &e) override;
        void mouseDrag(const juce::MouseEvent &e) override;
        void mouseDoubleClick(const juce::MouseEvent &e) override;

        int getChannelIndex() const noexcept { return channelIndex_; }
        void updateFromState();
        void repaintMeter();
        void setTheme(const Theme &t);

      private:
        MixerView &owner;
        PluginProcessor &processor;
        int channelIndex_ = 0;
        Theme theme = Theme::sketch();

        HandButton soloBtn {"S", true};
        HandButton muteBtn {"M", true};
        HandButton phaseBtn {"0", true};
        HandButton busBtn {"M 1/2"};

        juce::Rectangle<float> panBarBounds;
        juce::Rectangle<float> faderTrackBounds;
        juce::Rectangle<float> faderThumbBounds;
        juce::Rectangle<float> meterBounds;
        float lastDisplayedPeak = -1.0f;

        bool draggingFader = false;
        bool draggingPan = false;
    };

    //==========================================================================
    // Master Strip Component (Clean Master Gain, Balance Pan & Stereo Meters)
    //==========================================================================
    class MasterStripComponent : public juce::Component
    {
      public:
        MasterStripComponent(MixerView &owner, PluginProcessor &processor);

        void paint(juce::Graphics &g) override;
        void resized() override;
        void mouseDown(const juce::MouseEvent &e) override;
        void mouseDrag(const juce::MouseEvent &e) override;
        void mouseDoubleClick(const juce::MouseEvent &e) override;

        void updateFromState();
        void repaintMeter();
        void setTheme(const Theme &t);

      private:
        MixerView &owner;
        PluginProcessor &processor;
        Theme theme = Theme::sketch();

        juce::Rectangle<float> panBarBounds;
        juce::Rectangle<float> faderTrackBounds;
        juce::Rectangle<float> faderThumbBounds;
        juce::Rectangle<float> meterLBounds;
        juce::Rectangle<float> meterRBounds;
        float lastDisplayedPeakL = -1.0f;
        float lastDisplayedPeakR = -1.0f;

        bool draggingFader = false;
        bool draggingPan = false;
    };

    //==========================================================================
    // Subcomponents & Containers
    //==========================================================================
    juce::Viewport channelViewport;
    std::unique_ptr<juce::Component> channelContainer;
    std::vector<std::unique_ptr<ChannelStripComponent>> channelStrips;

    std::unique_ptr<MasterStripComponent> masterStrip;
    HandButton resetMixBtn {"RESET MIX", false};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerView)
};

} // namespace glorp
