/*
    MixerView.cpp - Clean per-mic balance & output bus routing console for GlorpDrums.
*/

#include "MixerView.h"

namespace glorp
{

namespace
{
juce::Colour getMicColor(const juce::String &name)
{
    const auto n = name.toLowerCase();
    if (n.contains("kick") || n.contains("kdrum"))
        return juce::Colour(0xffe67e22); // Orange
    if (n.contains("snare"))
        return juce::Colour(0xff2ecc71); // Emerald Green
    if (n.contains("hihat") || n.contains("hh"))
        return juce::Colour(0xfff1c40f); // Amber / Yellow
    if (n.contains("tom"))
        return juce::Colour(0xff00d2d3); // Cyan
    if (n.contains("ride") || n.contains("crash") || n.contains("cymbal") || n.contains("splash")
        || n.contains("china"))
        return juce::Colour(0xffff4757); // Vibrant Magenta
    if (n.contains("overhead") || n.contains("oh"))
        return juce::Colour(0xff3498db); // Sky Blue
    if (n.contains("room") || n.contains("amb"))
        return juce::Colour(0xff9b59b6); // Purple
    return juce::Colour(0xff1abc9c);     // Teal default
}

float linearToDb(float linear) noexcept
{
    return linear > 1.0e-5f ? 20.0f * std::log10(linear) : -100.0f;
}

float dbToNormalized(float db) noexcept
{
    // Maps -60dB .. +6dB to 0.0 .. 1.0
    if (db <= -60.0f)
        return 0.0f;
    if (db >= 6.0f)
        return 1.0f;
    return (db + 60.0f) / 66.0f;
}

float normalizedToGain(float norm) noexcept
{
    // 0.0 = -inf (0.0), 0.75 = 0dB (1.0), 1.0 = +6dB (2.0)
    if (norm <= 0.01f)
        return 0.0f;
    if (norm <= 0.75f)
    {
        const float t = norm / 0.75f;
        return std::pow(t, 2.5f);
    }
    const float t = (norm - 0.75f) / 0.25f;
    return 1.0f + t * 1.0f;
}

float gainToNormalized(float gain) noexcept
{
    if (gain <= 0.001f)
        return 0.0f;
    if (gain <= 1.0f)
        return std::pow(gain, 1.0f / 2.5f) * 0.75f;
    return 0.75f + std::clamp((gain - 1.0f), 0.0f, 1.0f) * 0.25f;
}

juce::String formatDb(float gain)
{
    if (gain <= 0.001f)
        return "-inf";
    const float db = linearToDb(gain);
    if (std::abs(db) < 0.05f)
        return "0.0 dB";
    return (db > 0.0f ? "+" : "") + juce::String(db, 1) + " dB";
}
} // namespace

//==============================================================================
// HandButton
//==============================================================================

MixerView::HandButton::HandButton(const juce::String &name, bool isToggle) : juce::Button(name), isToggle_(isToggle)
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void MixerView::HandButton::paintButton(juce::Graphics &g, bool isHover, bool isDown)
{
    const auto r = getLocalBounds().toFloat().reduced(1.0f);
    const auto ink = theme.ink;

    // Comic offset drop shadow (light non-minimal mode only)
    if (!theme.isDark && !theme.minimalStyle)
    {
        g.setColour(ink.withAlpha(0.35f));
        g.fillRoundedRectangle(r.translated(2.0f, 2.0f), 4.0f);
    }

    juce::Colour bg;
    if (active)
        bg = activeColour;
    else if (isDown)
        bg = theme.isDark ? theme.panelEdge : juce::Colour(0xffe5e9dc);
    else if (isHover)
        bg = theme.isDark ? theme.panel.brighter(0.08f) : juce::Colour(0xfff4f6ee);
    else
        bg = theme.minimalStyle ? theme.trough : theme.panel;

    g.setColour(bg);
    g.fillRoundedRectangle(r, 4.0f);

    const auto borderCol = isHover ? theme.accent : theme.panelEdge;
    drawSketchRect(g, r, borderCol, active ? 1.8f : 1.2f);

    const bool whiteText = active ? (activeColour.getPerceivedBrightness() <= 0.62f) : theme.isDark;
    g.setColour(whiteText ? juce::Colours::white : (active ? juce::Colour(0xff111215) : theme.ink));
    g.setFont(displayFont(std::min(r.getHeight() * 0.56f, 12.5f)));
    g.drawFittedText(getButtonText(), r.reduced(2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.72f);
}

//==============================================================================
// ChannelStripComponent
//==============================================================================

MixerView::ChannelStripComponent::ChannelStripComponent(MixerView &o, PluginProcessor &proc, int chIdx)
    : owner(o), processor(proc), channelIndex_(chIdx)
{
    soloBtn.setButtonText("S");
    soloBtn.activeColour = juce::Colour(0xfff1c40f);
    soloBtn.onClick = [this]()
    {
        auto params = processor.getSampler().getMicStripParams(channelIndex_);
        params.solo = !params.solo;
        processor.getSampler().setMicStripParams(channelIndex_, params);
        soloBtn.setActive(params.solo);
    };
    addAndMakeVisible(soloBtn);

    muteBtn.setButtonText("M");
    muteBtn.activeColour = juce::Colour(0xffe74c3c);
    muteBtn.onClick = [this]()
    {
        auto params = processor.getSampler().getMicStripParams(channelIndex_);
        params.mute = !params.mute;
        processor.getSampler().setMicStripParams(channelIndex_, params);
        muteBtn.setActive(params.mute);
    };
    addAndMakeVisible(muteBtn);

    phaseBtn.setButtonText(juce::CharPointer_UTF8("\xc3\x98")); // Ø
    phaseBtn.activeColour = juce::Colour(0xff2ed3b7);
    phaseBtn.onClick = [this]()
    {
        auto params = processor.getSampler().getMicStripParams(channelIndex_);
        params.phaseInvert = !params.phaseInvert;
        processor.getSampler().setMicStripParams(channelIndex_, params);
        phaseBtn.setActive(params.phaseInvert);
    };
    addAndMakeVisible(phaseBtn);

    busBtn.onClick = [this]()
    {
        juce::PopupMenu menu;
        const int currentBus = processor.getSampler().getMicOutputBus(channelIndex_);
        for (int b = 0; b < 16; ++b)
        {
            const juce::String busLabel =
                (b == 0) ? "Out 1/2 (Master Mix)" : ("Out " + juce::String(b * 2 + 1) + "/" + juce::String(b * 2 + 2));
            menu.addItem(busLabel,
                         true,
                         b == currentBus,
                         [this, b]()
                         {
                             processor.getSampler().setMicOutputBus(channelIndex_, b);
                             updateFromState();
                         });
        }

        if (currentBus > 0)
        {
            const auto curParams = processor.getSampler().getMicStripParams(channelIndex_);
            menu.addSeparator();
            menu.addItem("Also Send to Master (Out 1/2)",
                         true,
                         curParams.sendToMaster,
                         [this]()
                         {
                             auto p = processor.getSampler().getMicStripParams(channelIndex_);
                             p.sendToMaster = !p.sendToMaster;
                             processor.getSampler().setMicStripParams(channelIndex_, p);
                             updateFromState();
                         });
        }

        juce::PopupMenu::Options opts;
        opts = opts.withTargetComponent(&busBtn).withParentComponent(&owner);
        menu.showMenuAsync(opts);
    };
    addAndMakeVisible(busBtn);

    updateFromState();
    setTheme(owner.theme);
}

void MixerView::ChannelStripComponent::updateFromState()
{
    const auto params = processor.getSampler().getMicStripParams(channelIndex_);
    soloBtn.setActive(params.solo);
    muteBtn.setActive(params.mute);
    phaseBtn.setActive(params.phaseInvert);

    const int b = processor.getSampler().getMicOutputBus(channelIndex_);
    busBtn.setButtonText(b == 0 ? "M 1/2" : (juce::String(b * 2 + 1) + "/" + juce::String(b * 2 + 2)));
    busBtn.activeColour = (b == 0) ? theme.accent : juce::Colour(0xff3498db);
    busBtn.setActive(b > 0);

    repaint();
}

void MixerView::ChannelStripComponent::resized()
{
    const auto r = getLocalBounds().toFloat();
    const bool isCompact = (r.getHeight() < 300.0f);

    const float panY = isCompact ? 32.0f : 38.0f;
    const float panH = isCompact ? 16.0f : 20.0f;
    panBarBounds = juce::Rectangle<float>(r.getX() + 7.0f, panY, r.getWidth() - 14.0f, panH);

    const float btnGap = 3.0f;
    const float topBtnW = (r.getWidth() - 14.0f - btnGap * 2.0f) / 3.0f;
    const float btnY = panY + panH + 6.0f;
    const float btnH = isCompact ? 20.0f : 23.0f;

    soloBtn.setBounds(
        static_cast<int>(r.getX() + 7.0f), static_cast<int>(btnY), static_cast<int>(topBtnW), static_cast<int>(btnH));
    muteBtn.setBounds(static_cast<int>(r.getX() + 7.0f + topBtnW + btnGap),
                      static_cast<int>(btnY),
                      static_cast<int>(topBtnW),
                      static_cast<int>(btnH));
    phaseBtn.setBounds(static_cast<int>(r.getX() + 7.0f + (topBtnW + btnGap) * 2.0f),
                       static_cast<int>(btnY),
                       static_cast<int>(topBtnW),
                       static_cast<int>(btnH));

    // Fader & Meter area
    const float faderTop = btnY + btnH + 8.0f;
    const float faderBottom = isCompact ? (r.getBottom() - 44.0f) : (r.getBottom() - 56.0f);
    const float faderH = std::max(30.0f, faderBottom - faderTop);

    faderTrackBounds = juce::Rectangle<float>(r.getX() + 14.0f, faderTop, 24.0f, faderH);
    meterBounds = juce::Rectangle<float>(r.getX() + 46.0f, faderTop, 16.0f, faderH);

    const auto params = processor.getSampler().getMicStripParams(channelIndex_);
    const float norm = gainToNormalized(params.level);
    const float thumbY =
        faderTrackBounds.getBottom() - norm * faderTrackBounds.getHeight() - (isCompact ? 8.0f : 10.0f);
    faderThumbBounds = juce::Rectangle<float>(
        faderTrackBounds.getX() - 4.0f, thumbY, faderTrackBounds.getWidth() + 8.0f, isCompact ? 16.0f : 20.0f);

    const float busH = isCompact ? 18.0f : 22.0f;
    busBtn.setBounds(static_cast<int>(r.getX() + 6.0f),
                     static_cast<int>(r.getBottom() - (busH + 3.0f)),
                     static_cast<int>(r.getWidth() - 12.0f),
                     static_cast<int>(busH));
}

void MixerView::ChannelStripComponent::setTheme(const Theme &t)
{
    theme = t;
    soloBtn.setTheme(t);
    muteBtn.setTheme(t);
    phaseBtn.setTheme(t);
    busBtn.setTheme(t);
    repaint();
}

void MixerView::ChannelStripComponent::paint(juce::Graphics &g)
{
    const auto r = getLocalBounds().toFloat().reduced(2.0f);
    const auto name = processor.getSampler().micStripTitle(channelIndex_);
    const auto accent = getMicColor(name);
    const auto params = processor.getSampler().getMicStripParams(channelIndex_);
    const auto ink = theme.ink;

    // Comic offset drop shadow (light non-minimal mode only)
    if (!theme.isDark && !theme.minimalStyle)
    {
        g.setColour(ink.withAlpha(0.32f));
        g.fillRoundedRectangle(r.translated(3.0f, 3.0f), 6.0f);
    }

    // Strip background
    g.setColour(theme.panel);
    g.fillRoundedRectangle(r, 6.0f);
    drawSketchRect(
        g, r, theme.panelEdge, theme.minimalStyle ? 1.0f : 1.8f, static_cast<uint32_t>(channelIndex_ * 7 + 13));

    // Top Channel Badge
    auto badgeR = juce::Rectangle<float>(r.getX() + 4.0f, r.getY() + 4.0f, r.getWidth() - 8.0f, 26.0f);
    g.setColour(accent);
    g.fillRoundedRectangle(badgeR, 4.0f);
    if (!theme.minimalStyle)
        drawSketchRect(
            g, badgeR, theme.isDark ? theme.panelEdge : ink, 1.5f, static_cast<uint32_t>(channelIndex_ * 11 + 3));

    g.setColour(accent.getPerceivedBrightness() > 0.68f ? juce::Colour(0xff101114) : juce::Colours::white);
    g.setFont(displayFont(11.0f));
    g.drawFittedText(name.toUpperCase(), badgeR.reduced(3.0f).toNearestInt(), juce::Justification::centred, 1);

    // Pan Bar
    g.setColour(theme.trough);
    g.fillRoundedRectangle(panBarBounds, 3.0f);
    drawSketchRect(g, panBarBounds, theme.panelEdge, theme.minimalStyle ? 1.0f : 1.2f, 99);

    const float centerX = panBarBounds.getCentreX();
    const float panOffset = params.pan * (panBarBounds.getWidth() * 0.45f);
    if (std::abs(params.pan) > 0.02f)
    {
        g.setColour(theme.accent);
        if (params.pan > 0.0f)
            g.fillRect(centerX, panBarBounds.getY() + 2.0f, panOffset, panBarBounds.getHeight() - 4.0f);
        else
            g.fillRect(centerX + panOffset, panBarBounds.getY() + 2.0f, -panOffset, panBarBounds.getHeight() - 4.0f);
    }
    g.setColour(theme.inkSoft);
    g.drawVerticalLine(static_cast<int>(centerX), panBarBounds.getY(), panBarBounds.getBottom());

    g.setColour(theme.ink);
    g.setFont(displayFont(9.5f));
    juce::String panStr = "C";
    if (params.pan < -0.05f)
        panStr = "L" + juce::String(static_cast<int>(-params.pan * 100.0f));
    else if (params.pan > 0.05f)
        panStr = "R" + juce::String(static_cast<int>(params.pan * 100.0f));
    g.drawText(panStr, panBarBounds, juce::Justification::centred, false);

    // Fader Track
    g.setColour(theme.trough);
    g.fillRoundedRectangle(faderTrackBounds, 4.0f);
    drawSketchRect(g, faderTrackBounds, theme.panelEdge, theme.minimalStyle ? 1.0f : 1.4f, 101);

    // 0dB Tick mark
    const float zeroY = faderTrackBounds.getBottom() - 0.75f * faderTrackBounds.getHeight();
    g.setColour(theme.ink.withAlpha(0.6f));
    g.drawHorizontalLine(static_cast<int>(zeroY), faderTrackBounds.getX() - 4.0f, faderTrackBounds.getX());

    // LED Meter
    g.setColour(theme.trough);
    g.fillRoundedRectangle(meterBounds, 3.0f);
    drawSketchRect(g, meterBounds, theme.panelEdge, theme.minimalStyle ? 1.0f : 1.3f, 202);

    const float peakL = processor.getSampler().getMicPeakL(channelIndex_);
    const float rmsL = processor.getSampler().getMicRmsL(channelIndex_);
    const float normPeak = dbToNormalized(linearToDb(peakL));
    const float normRms = dbToNormalized(linearToDb(rmsL));

    const float meterH = meterBounds.getHeight() - 4.0f;
    const float meterW = meterBounds.getWidth() - 4.0f;
    const float meterX = meterBounds.getX() + 2.0f;
    const float meterY = meterBounds.getY() + 2.0f;

    if (normRms > 0.01f)
    {
        constexpr int numSegs = 16;
        const int activeSegs = std::clamp(static_cast<int>(normRms * numSegs), 1, numSegs);
        const float segH = meterH / numSegs;

        for (int s = 0; s < activeSegs; ++s)
        {
            const float sy = meterY + meterH - (s + 1) * segH;
            juce::Colour segCol = juce::Colour(0xff2ecc71);
            if (s >= 13)
                segCol = juce::Colour(0xffe74c3c);
            else if (s >= 10)
                segCol = juce::Colour(0xfff1c40f);

            g.setColour(segCol);
            g.fillRoundedRectangle(meterX, sy + 0.5f, meterW, segH - 1.0f, 1.0f);
        }
    }

    if (normPeak > 0.02f)
    {
        const float peakY = meterY + meterH - normPeak * meterH;
        g.setColour(normPeak >= 0.98f ? juce::Colour(0xffe74c3c) : theme.ink);
        g.fillRect(meterX, peakY - 1.0f, meterW, 2.0f);
    }

    // Fader Thumb
    const float normGain = gainToNormalized(params.level);
    const float thumbY = faderTrackBounds.getBottom() - normGain * faderTrackBounds.getHeight() - 10.0f;
    auto thumbR =
        juce::Rectangle<float>(faderTrackBounds.getX() - 5.0f, thumbY, faderTrackBounds.getWidth() + 10.0f, 20.0f);

    if (!theme.isDark && !theme.minimalStyle)
    {
        g.setColour(ink.withAlpha(0.4f));
        g.fillRoundedRectangle(thumbR.translated(2.0f, 2.0f), 3.0f);
    }

    g.setColour(theme.panel);
    g.fillRoundedRectangle(thumbR, 3.0f);
    drawSketchRect(g, thumbR, theme.panelEdge, theme.minimalStyle ? 1.2f : 1.8f, 55);

    g.setColour(accent);
    g.fillRect(thumbR.getX() + 2.0f, thumbR.getCentreY() - 1.5f, thumbR.getWidth() - 4.0f, 3.0f);

    // Numeric dB Display
    const bool isCompact = (r.getHeight() < 300.0f);
    const float dbY = isCompact ? (r.getBottom() - 41.0f) : (r.getBottom() - 50.0f);
    auto dbRect = juce::Rectangle<float>(r.getX() + 4.0f, dbY, r.getWidth() - 8.0f, isCompact ? 16.0f : 18.0f);
    g.setColour(theme.trough);
    g.fillRoundedRectangle(dbRect, 3.0f);
    drawSketchRect(g, dbRect, theme.panelEdge, theme.minimalStyle ? 1.0f : 1.2f, 77);

    g.setColour(params.level > 1.0f ? juce::Colour(0xffd03020) : theme.ink);
    g.setFont(displayFont(isCompact ? 8.5f : 9.5f));
    g.drawText(formatDb(params.level), dbRect, juce::Justification::centred, false);
}

void MixerView::ChannelStripComponent::mouseDown(const juce::MouseEvent &e)
{
    const auto p = e.position;
    if (panBarBounds.contains(p))
    {
        draggingPan = true;
        mouseDrag(e);
    }
    else if (p.y >= faderTrackBounds.getY() - 10.0f && p.y <= faderTrackBounds.getBottom() + 10.0f)
    {
        draggingFader = true;
        mouseDrag(e);
    }
}

void MixerView::ChannelStripComponent::mouseDrag(const juce::MouseEvent &e)
{
    if (draggingPan)
    {
        const float relX = (e.position.x - panBarBounds.getX()) / panBarBounds.getWidth();
        const float newPan = std::clamp(relX * 2.0f - 1.0f, -1.0f, 1.0f);
        auto params = processor.getSampler().getMicStripParams(channelIndex_);
        params.pan = newPan;
        processor.getSampler().setMicStripParams(channelIndex_, params);
        repaint();
    }
    else if (draggingFader)
    {
        const float norm =
            std::clamp((faderTrackBounds.getBottom() - e.position.y) / faderTrackBounds.getHeight(), 0.0f, 1.0f);
        const float newLevel = normalizedToGain(norm);
        auto params = processor.getSampler().getMicStripParams(channelIndex_);
        params.level = newLevel;
        processor.getSampler().setMicStripParams(channelIndex_, params);
        repaint();
    }
}

void MixerView::ChannelStripComponent::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (panBarBounds.contains(e.position))
    {
        auto params = processor.getSampler().getMicStripParams(channelIndex_);
        params.pan = 0.0f;
        processor.getSampler().setMicStripParams(channelIndex_, params);
        repaint();
    }
    else if (faderTrackBounds.expanded(10.0f, 0.0f).contains(e.position))
    {
        auto params = processor.getSampler().getMicStripParams(channelIndex_);
        params.level = 1.0f; // 0.0 dB unity
        processor.getSampler().setMicStripParams(channelIndex_, params);
        repaint();
    }
}

void MixerView::ChannelStripComponent::repaintMeter()
{
    const auto &sampler = processor.getSampler();
    const float peak = std::max(sampler.getMicPeakL(channelIndex_), sampler.getMicPeakR(channelIndex_));
    if (std::abs(peak - lastDisplayedPeak) > 0.002f || (peak == 0.0f && lastDisplayedPeak > 0.0f))
    {
        lastDisplayedPeak = peak;
        if (!meterBounds.isEmpty())
            repaint(meterBounds.expanded(2.0f).getSmallestIntegerContainer());
        else
            repaint();
    }
}

//==============================================================================
// MasterStripComponent
//==============================================================================

MixerView::MasterStripComponent::MasterStripComponent(MixerView &o, PluginProcessor &proc) : owner(o), processor(proc)
{
    updateFromState();
    setTheme(owner.theme);
}

void MixerView::MasterStripComponent::updateFromState()
{
    repaint();
}

void MixerView::MasterStripComponent::resized()
{
    const auto r = getLocalBounds().toFloat();
    const bool isCompact = (r.getHeight() < 300.0f);

    const float panY = isCompact ? 34.0f : 40.0f;
    const float panH = isCompact ? 16.0f : 20.0f;
    panBarBounds = juce::Rectangle<float>(r.getX() + 8.0f, panY, r.getWidth() - 16.0f, panH);

    const float faderTop = panY + panH + 12.0f;
    const float faderBottom = isCompact ? (r.getBottom() - 28.0f) : (r.getBottom() - 32.0f);
    const float faderH = std::max(30.0f, faderBottom - faderTop);

    faderTrackBounds = juce::Rectangle<float>(r.getX() + 14.0f, faderTop, 28.0f, faderH);
    meterLBounds = juce::Rectangle<float>(r.getX() + 48.0f, faderTop, 12.0f, faderH);
    meterRBounds = juce::Rectangle<float>(r.getX() + 63.0f, faderTop, 12.0f, faderH);
}

void MixerView::MasterStripComponent::setTheme(const Theme &t)
{
    theme = t;
    repaint();
}

void MixerView::MasterStripComponent::paint(juce::Graphics &g)
{
    const auto r = getLocalBounds().toFloat().reduced(2.0f);
    const auto params = processor.getSampler().getMasterStripParams();
    const auto ink = theme.ink;

    if (!theme.isDark && !theme.minimalStyle)
    {
        g.setColour(ink.withAlpha(0.25f));
        g.fillRoundedRectangle(r.translated(3.0f, 3.0f), 6.0f);
    }

    g.setColour(theme.panel);
    g.fillRoundedRectangle(r, 6.0f);
    drawSketchRect(g, r, theme.panelEdge, theme.minimalStyle ? 1.0f : 2.0f, 90);

    // Master Header Badge
    auto badgeR = juce::Rectangle<float>(r.getX() + 4.0f, r.getY() + 4.0f, r.getWidth() - 8.0f, 28.0f);
    if (!theme.isDark && !theme.minimalStyle)
    {
        g.setColour(ink.withAlpha(0.25f));
        g.fillRoundedRectangle(badgeR.translated(1.5f, 1.5f), 4.0f);
    }
    const auto badgeBg = theme.minimalStyle ? theme.accent : juce::Colour(0xffffeaa7);
    g.setColour(badgeBg);
    g.fillRoundedRectangle(badgeR, 4.0f);
    if (!theme.minimalStyle)
        drawSketchRect(g, badgeR, theme.isDark ? theme.panelEdge : ink, 1.5f, 91);

    g.setColour(theme.minimalStyle ? juce::Colours::white : juce::Colour(0xff101114));
    g.setFont(displayFont(12.0f));
    g.drawText("MASTER BUS", badgeR, juce::Justification::centred, false);

    // Master Pan Bar
    g.setColour(theme.trough);
    g.fillRoundedRectangle(panBarBounds, 3.0f);
    drawSketchRect(g, panBarBounds, theme.panelEdge, theme.minimalStyle ? 1.0f : 1.2f, 92);

    const float centerX = panBarBounds.getCentreX();
    const float panOffset = params.pan * (panBarBounds.getWidth() * 0.45f);
    if (std::abs(params.pan) > 0.02f)
    {
        g.setColour(theme.accent);
        if (params.pan > 0.0f)
            g.fillRect(centerX, panBarBounds.getY() + 2.0f, panOffset, panBarBounds.getHeight() - 4.0f);
        else
            g.fillRect(centerX + panOffset, panBarBounds.getY() + 2.0f, -panOffset, panBarBounds.getHeight() - 4.0f);
    }
    g.setColour(theme.inkSoft);
    g.drawVerticalLine(static_cast<int>(centerX), panBarBounds.getY(), panBarBounds.getBottom());

    g.setColour(theme.ink);
    g.setFont(displayFont(9.5f));
    juce::String panStr = "C";
    if (params.pan < -0.05f)
        panStr = "L" + juce::String(static_cast<int>(-params.pan * 100.0f));
    else if (params.pan > 0.05f)
        panStr = "R" + juce::String(static_cast<int>(params.pan * 100.0f));
    g.drawText(panStr, panBarBounds, juce::Justification::centred, false);

    // Fader Track
    g.setColour(theme.trough);
    g.fillRoundedRectangle(faderTrackBounds, 4.0f);
    drawSketchRect(g, faderTrackBounds, theme.panelEdge, theme.minimalStyle ? 1.0f : 1.2f, 93);

    const float zeroY = faderTrackBounds.getBottom() - 0.75f * faderTrackBounds.getHeight();
    g.setColour(theme.ink.withAlpha(0.6f));
    g.drawHorizontalLine(static_cast<int>(zeroY), faderTrackBounds.getX() - 3.0f, faderTrackBounds.getX());

    // Dual Stereo LED Meters
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto mR = (ch == 0 ? meterLBounds : meterRBounds);
        g.setColour(theme.trough);
        g.fillRoundedRectangle(mR, 2.0f);
        drawSketchRect(g, mR, theme.panelEdge, 1.0f, static_cast<uint32_t>(94 + ch));

        const float peak =
            (ch == 0 ? processor.getSampler().getMasterPeakL() : processor.getSampler().getMasterPeakR());
        const float rms = (ch == 0 ? processor.getSampler().getMasterRmsL() : processor.getSampler().getMasterRmsR());
        const float normPeak = dbToNormalized(linearToDb(peak));
        const float normRms = dbToNormalized(linearToDb(rms));

        const float mH = mR.getHeight() - 4.0f;
        const float mW = mR.getWidth() - 4.0f;
        const float mX = mR.getX() + 2.0f;
        const float mY = mR.getY() + 2.0f;

        if (normRms > 0.01f)
        {
            constexpr int numSegs = 16;
            const int activeSegs = std::clamp(static_cast<int>(normRms * numSegs), 1, numSegs);
            const float segH = mH / numSegs;

            for (int s = 0; s < activeSegs; ++s)
            {
                const float sy = mY + mH - (s + 1) * segH;
                juce::Colour segCol = juce::Colour(0xff2ecc71);
                if (s >= 13)
                    segCol = juce::Colour(0xffe74c3c);
                else if (s >= 10)
                    segCol = juce::Colour(0xfff1c40f);

                g.setColour(segCol);
                g.fillRoundedRectangle(mX, sy + 0.5f, mW, segH - 1.0f, 1.0f);
            }
        }

        if (normPeak > 0.02f)
        {
            const float peakY = mY + mH - normPeak * mH;
            g.setColour(normPeak >= 0.98f ? juce::Colour(0xffe74c3c) : theme.ink);
            g.fillRect(mX, peakY - 1.0f, mW, 2.0f);
        }
    }

    // Master Fader Cap
    const float normGain = gainToNormalized(params.level);
    const float thumbY = faderTrackBounds.getBottom() - normGain * faderTrackBounds.getHeight() - 10.0f;
    auto thumbR =
        juce::Rectangle<float>(faderTrackBounds.getX() - 4.0f, thumbY, faderTrackBounds.getWidth() + 8.0f, 20.0f);

    if (!theme.isDark && !theme.minimalStyle)
    {
        g.setColour(ink.withAlpha(0.4f));
        g.fillRoundedRectangle(thumbR.translated(2.0f, 2.0f), 3.0f);
    }

    g.setColour(theme.panel);
    g.fillRoundedRectangle(thumbR, 3.0f);
    drawSketchRect(g, thumbR, theme.panelEdge, theme.minimalStyle ? 1.2f : 1.8f, 97);

    g.setColour(theme.minimalStyle ? theme.accent : juce::Colour(0xffe74c3c));
    g.fillRect(thumbR.getX() + 2.0f, thumbR.getCentreY() - 1.5f, thumbR.getWidth() - 4.0f, 3.0f);

    // Master dB display
    const bool isCompact = (r.getHeight() < 300.0f);
    auto dbRect = juce::Rectangle<float>(r.getX() + 6.0f,
                                         isCompact ? (r.getBottom() - 24.0f) : (r.getBottom() - 26.0f),
                                         r.getWidth() - 12.0f,
                                         isCompact ? 18.0f : 20.0f);
    g.setColour(theme.trough);
    g.fillRoundedRectangle(dbRect, 3.0f);
    drawSketchRect(g, dbRect, theme.panelEdge, theme.minimalStyle ? 1.0f : 1.2f, 98);

    g.setColour(params.level > 1.0f ? juce::Colour(0xffd03020) : theme.ink);
    g.setFont(displayFont(isCompact ? 9.0f : 10.0f));
    g.drawText(formatDb(params.level), dbRect, juce::Justification::centred, false);
}

void MixerView::MasterStripComponent::mouseDown(const juce::MouseEvent &e)
{
    if (panBarBounds.contains(e.position))
    {
        draggingPan = true;
        mouseDrag(e);
    }
    else if (e.position.y >= faderTrackBounds.getY() - 10.0f && e.position.y <= faderTrackBounds.getBottom() + 10.0f)
    {
        draggingFader = true;
        mouseDrag(e);
    }
}

void MixerView::MasterStripComponent::mouseDrag(const juce::MouseEvent &e)
{
    if (draggingPan)
    {
        const float relX = (e.position.x - panBarBounds.getX()) / panBarBounds.getWidth();
        const float newPan = std::clamp(relX * 2.0f - 1.0f, -1.0f, 1.0f);
        auto params = processor.getSampler().getMasterStripParams();
        params.pan = newPan;
        processor.getSampler().setMasterStripParams(params);
        repaint();
    }
    else if (draggingFader)
    {
        const float norm =
            std::clamp((faderTrackBounds.getBottom() - e.position.y) / faderTrackBounds.getHeight(), 0.0f, 1.0f);
        const float newLevel = normalizedToGain(norm);
        auto params = processor.getSampler().getMasterStripParams();
        params.level = newLevel;
        processor.getSampler().setMasterStripParams(params);
        repaint();
    }
}

void MixerView::MasterStripComponent::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (panBarBounds.contains(e.position))
    {
        auto params = processor.getSampler().getMasterStripParams();
        params.pan = 0.0f;
        processor.getSampler().setMasterStripParams(params);
        repaint();
    }
    else if (faderTrackBounds.expanded(10.0f, 0.0f).contains(e.position))
    {
        auto params = processor.getSampler().getMasterStripParams();
        params.level = 1.0f; // 0.0 dB unity
        processor.getSampler().setMasterStripParams(params);
        repaint();
    }
}

void MixerView::MasterStripComponent::repaintMeter()
{
    const auto &sampler = processor.getSampler();
    const float peakL = sampler.getMasterPeakL();
    const float peakR = sampler.getMasterPeakR();
    if (std::abs(peakL - lastDisplayedPeakL) > 0.002f || std::abs(peakR - lastDisplayedPeakR) > 0.002f
        || ((peakL == 0.0f && peakR == 0.0f) && (lastDisplayedPeakL > 0.0f || lastDisplayedPeakR > 0.0f)))
    {
        lastDisplayedPeakL = peakL;
        lastDisplayedPeakR = peakR;
        if (!meterLBounds.isEmpty() && !meterRBounds.isEmpty())
            repaint(meterLBounds.getUnion(meterRBounds).expanded(2.0f).getSmallestIntegerContainer());
        else
            repaint();
    }
}

//==============================================================================
// MixerView
//==============================================================================

MixerView::MixerView(PluginProcessor &proc) : processor(proc)
{
    channelContainer = std::make_unique<juce::Component>();
    channelViewport.setViewedComponent(channelContainer.get(), false);
    channelViewport.setScrollBarsShown(false, true, false, false);
    addAndMakeVisible(channelViewport);

    masterStrip = std::make_unique<MasterStripComponent>(*this, processor);
    addAndMakeVisible(*masterStrip);

    resetMixBtn.onClick = [this]() { resetAllToUnity(); };
    addAndMakeVisible(resetMixBtn);

    refreshChannels();
    startTimerHz(30);
}

MixerView::~MixerView()
{
    stopTimer();
}

void MixerView::refreshChannels()
{
    channelStrips.clear();
    const int numMics = processor.getSampler().numMicStrips();

    for (int i = 0; i < numMics; ++i)
    {
        auto strip = std::make_unique<ChannelStripComponent>(*this, processor, i);
        strip->setTheme(theme);
        channelContainer->addAndMakeVisible(*strip);
        channelStrips.push_back(std::move(strip));
    }

    if (masterStrip != nullptr)
        masterStrip->updateFromState();

    resized();
    repaint();
}

void MixerView::resetAllToUnity()
{
    auto &sampler = processor.getSampler();
    const int numMics = sampler.numMicStrips();
    for (int i = 0; i < numMics; ++i)
    {
        auto p = sampler.getMicStripParams(i);
        p.level = 1.0f;
        p.pan = 0.0f;
        p.mute = false;
        p.solo = false;
        p.phaseInvert = false;
        sampler.setMicStripParams(i, p);
    }

    MasterStripParams mp;
    mp.level = 1.0f;
    mp.pan = 0.0f;
    sampler.setMasterStripParams(mp);

    for (auto &s : channelStrips)
        s->updateFromState();

    if (masterStrip != nullptr)
        masterStrip->updateFromState();

    repaint();
}

void MixerView::timerCallback()
{
    if (!isVisible())
        return;

    for (auto &s : channelStrips)
        s->repaintMeter();

    if (masterStrip != nullptr)
        masterStrip->repaintMeter();
}

void MixerView::resized()
{
    const auto r = getLocalBounds().toFloat();

    // Header right: Reset Mix button
    const int resetW = 104;
    resetMixBtn.setBounds(getWidth() - resetW - 10, 10, resetW, 26);

    // Channel Strips vs Master Strip
    const float contentY = 46.0f;
    const float contentH = std::max(120.0f, r.getHeight() - contentY - 8.0f);
    const float masterW = 100.0f;
    const float viewW = std::max(100.0f, r.getWidth() - masterW - 20.0f);

    channelViewport.setBounds(12, static_cast<int>(contentY), static_cast<int>(viewW), static_cast<int>(contentH));

    const float stripW = 88.0f;
    const float containerW = std::max(viewW, static_cast<float>(channelStrips.size()) * (stripW + 4.0f) + 12.0f);
    channelContainer->setBounds(0, 0, static_cast<int>(containerW), static_cast<int>(contentH));

    float curX = 4.0f;
    for (auto &s : channelStrips)
    {
        s->setBounds(static_cast<int>(curX), 0, static_cast<int>(stripW), static_cast<int>(contentH));
        curX += stripW + 4.0f;
    }

    masterStrip->setBounds(static_cast<int>(r.getWidth() - masterW - 8.0f),
                           static_cast<int>(contentY),
                           static_cast<int>(masterW),
                           static_cast<int>(contentH));
}

void MixerView::setTheme(const Theme &newTheme)
{
    theme = newTheme;
    resetMixBtn.setTheme(theme);

    for (auto &strip : channelStrips)
        if (strip != nullptr)
            strip->setTheme(theme);

    if (masterStrip != nullptr)
        masterStrip->setTheme(theme);

    repaint();
}

void MixerView::paint(juce::Graphics &g)
{
    g.fillAll(theme.background);

    const int textMaxW = std::max(120, resetMixBtn.getX() - 28);
    g.setColour(theme.ink);
    g.setFont(displayFont(14.0f));
    g.drawFittedText("MIC BALANCE & OUTPUT ROUTING",
                     juce::Rectangle<int>(16, 6, textMaxW, 18),
                     juce::Justification::centredLeft,
                     1,
                     0.75f);

    g.setColour(theme.inkSoft);
    g.setFont(uiFont(11.0f));
    g.drawFittedText("Raw unprocessed samples - level, pan, mute/solo, phase & DAW bus routing",
                     juce::Rectangle<int>(16, 24, textMaxW, 16),
                     juce::Justification::centredLeft,
                     1,
                     0.75f);
}

} // namespace glorp
