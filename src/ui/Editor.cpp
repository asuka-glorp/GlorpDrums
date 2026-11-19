#include "Editor.h"
#include "DebugLog.h"

namespace glorp
{

//==============================================================================
void Editor::MenuButton::paintButton(juce::Graphics &g, bool isHover, bool isDown)
{
    auto b = getLocalBounds().toFloat().reduced(2.0f);

    if (theme.minimalStyle)
    {
        if (active)
        {
            g.setColour(theme.accent);
            g.fillRoundedRectangle(b, 5.0f);
        }
        else if (isHover || isDown)
        {
            g.setColour(isDown ? theme.panelEdge : theme.panel);
            g.fillRoundedRectangle(b, 5.0f);
            g.setColour(theme.panelEdge);
            g.drawRoundedRectangle(b.reduced(0.5f), 5.0f, 1.0f);
        }

        g.setFont(displayFont(12.5f));
        g.setColour(active ? juce::Colours::white : (isHover ? theme.ink : theme.inkSoft));
        g.drawFittedText(getButtonText(), b.reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.72f);
        return;
    }

    if (active || isHover || isDown)
    {
        g.setColour(theme.accent.withAlpha(active ? 0.22f : (isDown ? 0.24f : 0.12f)));
        g.fillRoundedRectangle(b, 4.0f);
        drawSketchRect(g, b, theme.accent, active ? 1.8f : 1.5f, 7);
    }

    g.setFont(displayFont(19.0f));
    g.setColour((active || isHover) ? theme.accent : theme.ink);
    g.drawFittedText(getName(), b.reduced(2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.72f);
}

void Editor::MinimalThemeToggleButton::paintButton(juce::Graphics &g, bool isHover, bool isDown)
{
    const auto b = getLocalBounds().toFloat().reduced(2.0f);
    g.setColour(isDown ? theme.panelEdge : (isHover ? theme.panel : theme.trough));
    g.fillRoundedRectangle(b, 5.0f);
    g.setColour(isHover ? theme.accent : theme.panelEdge);
    g.drawRoundedRectangle(b.reduced(0.5f), 5.0f, 1.0f);

    const auto c = b.getCentre();
    const float r = std::min(b.getWidth(), b.getHeight()) * 0.27f;
    g.setColour(theme.ink);
    g.drawEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.4f);

    juce::Path half;
    half.addPieSegment(c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.0f, juce::MathConstants<float>::pi, 0.0f);
    g.fillPath(half);
}

void Editor::InstrumentSelectorButton::paintButton(juce::Graphics &g, bool isHover, bool /*isDown*/)
{
    auto b = getLocalBounds().toFloat().reduced(1.0f);

    if (theme.minimalStyle)
    {
        g.setColour(theme.trough);
        g.fillRoundedRectangle(b, 5.0f);
        g.setColour(isHover ? theme.accent : theme.panelEdge);
        g.drawRoundedRectangle(b.reduced(0.5f), 5.0f, 1.0f);

        const float dotRadius = 3.5f;
        g.setColour(theme.accent);
        g.fillEllipse(b.getX() + 10.0f - dotRadius, b.getCentreY() - dotRadius, dotRadius * 2.0f, dotRadius * 2.0f);

        juce::Path chevron;
        const float cx = b.getRight() - 12.0f;
        const float cy = b.getCentreY();
        chevron.startNewSubPath(cx - 3.5f, cy - 2.0f);
        chevron.lineTo(cx, cy + 2.0f);
        chevron.lineTo(cx + 3.5f, cy - 2.0f);
        g.setColour(theme.inkSoft);
        g.strokePath(chevron, juce::PathStrokeType(1.5f));

        auto textArea = b.withTrimmedLeft(20.0f).withTrimmedRight(18.0f);
        g.setFont(displayFont(13.5f));
        g.setColour(theme.ink);
        g.drawFittedText(
            currentName.toUpperCase(), textArea.toNearestInt(), juce::Justification::centredLeft, 1, 0.72f);
        return;
    }

    // Inner background
    g.setColour(theme.panel);
    g.fillRoundedRectangle(b, 4.0f);

    // Orange sketched border
    const auto borderCol = theme.accent;
    g.setColour(borderCol);
    drawSketchRect(g, b, borderCol, isHover ? 1.8f : 1.4f, 9);

    // Orange bullet dot
    const float dotRadius = 4.0f;
    const float dotX = b.getX() + 12.0f;
    const float dotY = b.getCentreY();
    g.setColour(borderCol);
    g.fillEllipse(dotX - dotRadius, dotY - dotRadius, dotRadius * 2.0f, dotRadius * 2.0f);

    // Down chevron on right
    juce::Path chevron;
    const float cx = b.getRight() - 14.0f;
    const float cy = b.getCentreY();
    chevron.startNewSubPath(cx - 4.0f, cy - 2.0f);
    chevron.lineTo(cx, cy + 2.5f);
    chevron.lineTo(cx + 4.0f, cy - 2.0f);
    g.setColour(borderCol);
    g.strokePath(chevron, juce::PathStrokeType(1.5f));

    // Instrument Name text
    auto textArea = b.withTrimmedLeft(22.0f).withTrimmedRight(20.0f);
    g.setFont(displayFont(16.0f));
    g.setColour(theme.isDark ? theme.accent : (isHover ? borderCol : theme.ink));
    g.drawText(currentName.toUpperCase(), textArea, juce::Justification::centred, true);
}

void Editor::KitSelectorButton::paintButton(juce::Graphics &g, bool isHover, bool /*isDown*/)
{
    auto b = getLocalBounds().toFloat().reduced(1.0f);

    if (theme.minimalStyle)
    {
        drawMinimalCard(g, b, theme, 5.0f, isHover ? theme.accent : theme.panelEdge, 1.0f);

        g.setFont(uiFont(10.5f).boldened());
        g.setColour(theme.inkSoft);
        g.drawText("ACTIVE KIT",
                   juce::Rectangle<float>(b.getX() + 12.0f, b.getY(), 72.0f, b.getHeight()),
                   juce::Justification::centredLeft,
                   false);

        juce::Path chevron;
        const float cx = b.getRight() - 14.0f;
        const float cy = b.getCentreY();
        chevron.startNewSubPath(cx - 4.0f, cy - 2.0f);
        chevron.lineTo(cx, cy + 2.5f);
        chevron.lineTo(cx + 4.0f, cy - 2.0f);
        g.setColour(isHover ? theme.accent : theme.inkSoft);
        g.strokePath(chevron, juce::PathStrokeType(1.5f));

        auto textArea = b.withTrimmedLeft(88.0f).withTrimmedRight(28.0f);
        g.setFont(displayFont(13.5f));
        g.setColour(theme.ink);
        g.drawText(currentName.toUpperCase(), textArea, juce::Justification::centred, true);
        return;
    }

    // Inner background
    g.setColour(theme.panel);
    g.fillRoundedRectangle(b, 4.0f);

    // Sketched border with orange hover accent
    const auto borderCol = isHover ? theme.accent : theme.panelEdge;
    drawSketchRect(g, b, borderCol, isHover ? 1.8f : 1.4f, 11);

    // Small comic "KIT:" label on left
    g.setFont(displayFont(12.0f));
    g.setColour(theme.inkSoft);
    g.drawText("KIT:",
               juce::Rectangle<float>(b.getX() + 10.0f, b.getY(), 32.0f, b.getHeight()),
               juce::Justification::centredLeft,
               false);

    // Down chevron on right
    juce::Path chevron;
    const float cx = b.getRight() - 14.0f;
    const float cy = b.getCentreY();
    chevron.startNewSubPath(cx - 4.0f, cy - 2.0f);
    chevron.lineTo(cx, cy + 2.5f);
    chevron.lineTo(cx + 4.0f, cy - 2.0f);
    g.setColour(isHover ? theme.accent : theme.ink);
    g.strokePath(chevron, juce::PathStrokeType(1.5f));

    // Kit title text in center
    auto textArea = b.withTrimmedLeft(44.0f).withTrimmedRight(24.0f);
    g.setFont(displayFont(15.0f));
    g.setColour(isHover ? theme.accent : theme.ink);
    g.drawText(currentName.toUpperCase(), textArea, juce::Justification::centred, true);
}

void Editor::OutputBusButton::paintButton(juce::Graphics &g, bool isHover, bool /*isDown*/)
{
    auto b = getLocalBounds().toFloat().reduced(1.0f);

    g.setColour(theme.minimalStyle ? theme.trough : theme.panel);
    g.fillRoundedRectangle(b, theme.minimalStyle ? 4.0f : 3.0f);

    const auto borderCol =
        isHover ? theme.accent
                : (theme.minimalStyle ? theme.panelEdge
                                      : (theme.isDark ? theme.panelEdge.withAlpha(0.6f) : juce::Colour(0x66111215)));
    drawSketchRect(g, b, borderCol, 1.0f, 4);

    const juce::String text = "OUT: " + juce::String(currentBus * 2 + 1) + "-" + juce::String(currentBus * 2 + 2)
                              + (currentBus == 0 ? " (MAIN)  ▼" : "  ▼");

    g.setFont(theme.minimalStyle ? uiFont(10.5f).boldened() : displayFont(12.5f));
    g.setColour(isHover ? theme.accent : (theme.minimalStyle ? theme.inkSoft : theme.ink));
    g.drawFittedText(text, b.reduced(3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.72f);
}

Editor::ZoneButton::ZoneButton(const juce::String &name, bool active) : juce::Button(name), isActive(active)
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void Editor::ZoneButton::setActive(bool active)
{
    if (isActive != active)
    {
        isActive = active;
        repaint();
    }
}

void Editor::ZoneButton::paintButton(juce::Graphics &g, bool isHover, bool /*isDown*/)
{
    auto b = getLocalBounds().toFloat().reduced(1.0f);

    if (theme.minimalStyle)
    {
        g.setColour(isActive ? theme.accent : (isHover ? theme.panelEdge.withAlpha(0.45f) : theme.trough));
        g.fillRoundedRectangle(b, 4.0f);
        g.setColour(isActive ? theme.accent : (isHover ? theme.accent.withAlpha(0.7f) : theme.panelEdge));
        g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);

        g.setFont(displayFont(11.0f));
        g.setColour(isActive ? juce::Colours::white : (isHover ? theme.ink : theme.inkSoft));
        g.drawFittedText(
            getName().toUpperCase(), b.reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.70f);
        return;
    }

    g.setColour(theme.panel);
    g.fillRoundedRectangle(b, 3.0f);

    if (isActive)
    {
        const auto orangeCol = theme.accent;
        drawSketchRect(g, b, orangeCol, isHover ? 1.8f : 1.4f, 5);
        g.setFont(displayFont(13.5f));
        g.setColour(orangeCol);
        g.drawFittedText(getName(), b.reduced(3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.72f);
    }
    else
    {
        const auto borderCol =
            isHover ? theme.accent : (theme.isDark ? theme.panelEdge.withAlpha(0.4f) : juce::Colour(0x66111215));
        drawSketchRect(g, b, borderCol, 1.0f, 3);
        g.setFont(displayFont(13.0f));
        g.setColour(isHover ? theme.accent : theme.inkSoft);
        g.drawFittedText(getName(), b.reduced(3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.72f);
    }
}

void Editor::LearnButton::setLearning(bool learning)
{
    if (isLearning_ != learning)
    {
        isLearning_ = learning;
        repaint();
    }
}

void Editor::LearnButton::paintButton(juce::Graphics &g, bool isHover, bool /*isDown*/)
{
    auto b = getLocalBounds().toFloat().reduced(1.0f);

    if (theme.minimalStyle)
    {
        const auto activeCol = isLearning_ ? theme.accentWarm : (isHover ? theme.accent : theme.trough);
        g.setColour(isLearning_ ? activeCol : (isHover ? theme.accent.withAlpha(0.18f) : theme.trough));
        g.fillRoundedRectangle(b, 4.0f);
        g.setColour(isLearning_ ? theme.accentWarm : (isHover ? theme.accent : theme.panelEdge));
        g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);

        g.setFont(displayFont(11.5f));
        g.setColour(isLearning_ ? juce::Colours::white : (isHover ? theme.accent : theme.ink));
        g.drawFittedText(isLearning_ ? armedLabel : idleLabel,
                         b.reduced(3.0f, 0.0f).toNearestInt(),
                         juce::Justification::centred,
                         1,
                         0.72f);
        return;
    }

    g.setColour(theme.panel);
    g.fillRoundedRectangle(b, 3.0f);

    const auto orangeCol = theme.accent;
    drawSketchRect(g, b, isLearning_ ? orangeCol : (isHover ? orangeCol : theme.panelEdge), isHover ? 1.8f : 1.4f, 7);

    g.setFont(displayFont(13.5f));
    if (isLearning_)
    {
        g.setColour(orangeCol);
        g.drawFittedText(armedLabel, b.reduced(2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.72f);
    }
    else
    {
        g.setColour(isHover ? orangeCol : (theme.isDark ? theme.accent : theme.ink));
        g.drawFittedText(idleLabel, b.reduced(2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.72f);
    }
}

Editor::NoteChipButton::NoteChipButton(int midiNote, const juce::String &label)
    : juce::Button(label), noteNumber(midiNote), noteLabel(label)
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTooltip("Click to remove MIDI note " + label + " (" + juce::String(midiNote) + ")");
}

void Editor::NoteChipButton::paintButton(juce::Graphics &g, bool isHover, bool isDown)
{
    const auto b = getLocalBounds().toFloat().reduced(0.5f);
    const auto dangerCol = juce::Colour(0xffe05353);

    if (theme.minimalStyle)
    {
        const auto bgCol = isDown ? dangerCol.withAlpha(0.32f)
                                  : (isHover ? dangerCol.withAlpha(0.18f) : theme.accent.withAlpha(0.16f));
        const auto edgeCol = isHover ? dangerCol : theme.accent.withAlpha(0.65f);
        g.setColour(bgCol);
        g.fillRoundedRectangle(b, 4.0f);
        g.setColour(edgeCol);
        g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);

        g.setFont(displayFont(10.5f));
        g.setColour(isHover ? dangerCol : theme.ink);
        g.drawFittedText(
            noteLabel + " x", b.reduced(3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.72f);
        return;
    }

    g.setColour(isHover ? dangerCol.withAlpha(0.16f) : theme.panel);
    g.fillRoundedRectangle(b, 3.0f);
    drawSketchRect(g, b, isHover ? dangerCol : theme.accent, isHover ? 1.5f : 1.1f, 4);

    g.setFont(displayFont(11.5f));
    g.setColour(isHover ? dangerCol : (theme.isDark ? theme.accent : theme.ink));
    g.drawFittedText(noteLabel + " x", b.reduced(3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.72f);
}

void Editor::CurveButton::paintButton(juce::Graphics &g, bool isHover, bool /*isDown*/)
{
    auto b = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(theme.minimalStyle ? theme.trough : theme.panel);
    g.fillRoundedRectangle(b, theme.minimalStyle ? 4.0f : 3.0f);

    const auto orangeCol = theme.accent;
    drawSketchRect(g,
                   b,
                   isHover ? orangeCol
                           : (theme.minimalStyle
                                  ? theme.panelEdge
                                  : (theme.isDark ? theme.panelEdge.withAlpha(0.6f) : juce::Colour(0xff7a7d7a))),
                   isHover ? 1.5f : 1.0f,
                   6);

    juce::String label = "CURVE: LIN";
    switch (currentCurve)
    {
        case VelocityCurve::logarithmic:
            label = "CURVE: LOG";
            break;
        case VelocityCurve::exponential:
            label = "CURVE: EXP";
            break;
        case VelocityCurve::sCurve:
            label = "CURVE: S-CURV";
            break;
        case VelocityCurve::linear:
        default:
            break;
    }

    g.setFont(theme.minimalStyle ? uiFont(10.5f).boldened() : displayFont(13.5f));
    g.setColour(isHover ? orangeCol : theme.ink);
    g.drawFittedText(label, b.reduced(3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.72f);
}

Editor::VelocityCurvePreview::VelocityCurvePreview()
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void Editor::VelocityCurvePreview::mouseDown(const juce::MouseEvent & /*e*/)
{
    if (onClick != nullptr)
        onClick();
}

void Editor::VelocityCurvePreview::paint(juce::Graphics &g)
{
    auto b = getLocalBounds().toFloat().reduced(2.0f);
    const auto ink = theme.ink;

    // Comic drop shadow (light mode only)
    if (!theme.isDark)
    {
        g.setColour(ink.withAlpha(0.35f));
        g.fillRoundedRectangle(b.translated(3.0f, 3.0f), 5.0f);
    }

    // Viewport background
    g.setColour(theme.panel);
    g.fillRoundedRectangle(b, 5.0f);

    // Sketched ink border
    drawSketchRect(g, b, theme.panelEdge, 1.8f, 42);

    // Plot area margins: left for 'out', bottom for 'in'
    const float labelMarginL = 18.0f;
    const float labelMarginB = 16.0f;
    const float padR = 10.0f;
    const float padT = 10.0f;

    const auto plotArea = juce::Rectangle<float>(b.getX() + labelMarginL,
                                                 b.getY() + padT,
                                                 std::max(10.0f, b.getWidth() - labelMarginL - padR),
                                                 std::max(10.0f, b.getHeight() - padT - labelMarginB));

    // Graph paper background: trough color
    g.setColour(theme.trough);
    g.fillRect(plotArea);

    // Pencil grid lines at 25%, 50%, 75%
    g.setColour(theme.isDark ? juce::Colour(0x28ffffff) : juce::Colour(0x444b4e54));
    for (int step = 1; step <= 3; ++step)
    {
        const float frac = step * 0.25f;
        const float gx = plotArea.getX() + frac * plotArea.getWidth();
        const float gy = plotArea.getY() + frac * plotArea.getHeight();

        static constexpr float dashLengths[] = {3.0f, 2.0f};
        g.drawDashedLine(juce::Line<float>(gx, plotArea.getY(), gx, plotArea.getBottom()), dashLengths, 2, 0.8f);
        g.drawDashedLine(juce::Line<float>(plotArea.getX(), gy, plotArea.getRight(), gy), dashLengths, 2, 0.8f);
    }

    // Border around plot area
    drawSketchRect(g, plotArea, theme.isDark ? theme.panelEdge.withAlpha(0.6f) : ink, 1.2f, 88);

    // Axis labels: "OUT" on left, "IN" on bottom in comic font
    g.setFont(displayFont(9.5f));
    g.setColour(theme.ink);

    // "OUT" stacked vertically
    const auto leftLabelArea =
        juce::Rectangle<float>(b.getX() + 2.0f, plotArea.getY(), labelMarginL - 4.0f, plotArea.getHeight());
    g.drawFittedText("O\nU\nT", leftLabelArea.toNearestInt(), juce::Justification::centred, 3);

    // "IN" centered along bottom
    const auto bottomLabelArea =
        juce::Rectangle<float>(plotArea.getX(), plotArea.getBottom() + 1.0f, plotArea.getWidth(), labelMarginB - 2.0f);
    g.drawText("IN", bottomLabelArea, juce::Justification::centred, false);

    // Plot response curve: y = f(x)
    juce::Path curvePath;
    const int numSegments = 48;
    for (int i = 0; i <= numSegments; ++i)
    {
        const float x = static_cast<float>(i) / static_cast<float>(numSegments);
        float y = x;
        switch (currentCurve)
        {
            case VelocityCurve::logarithmic:
                y = std::sqrt(x);
                break;
            case VelocityCurve::exponential:
                y = x * x;
                break;
            case VelocityCurve::sCurve:
                y = x * x * (3.0f - 2.0f * x);
                break;
            case VelocityCurve::linear:
            default:
                y = x;
                break;
        }

        const float px = plotArea.getX() + x * plotArea.getWidth();
        const float py = plotArea.getBottom() - y * plotArea.getHeight();

        if (i == 0)
            curvePath.startNewSubPath(px, py);
        else
            curvePath.lineTo(px, py);
    }

    // Bold comic ink outline under the curve (or clean minimal curve fill)
    if (theme.minimalStyle)
    {
        juce::Path fillPath(curvePath);
        fillPath.lineTo(plotArea.getRight(), plotArea.getBottom());
        fillPath.lineTo(plotArea.getX(), plotArea.getBottom());
        fillPath.closeSubPath();
        g.setColour(theme.accent.withAlpha(0.18f));
        g.fillPath(fillPath);

        g.setColour(theme.accent);
        g.strokePath(curvePath,
                     juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
        g.setColour(theme.isDark ? juce::Colours::black : ink);
        g.strokePath(curvePath,
                     juce::PathStrokeType(3.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Vibrant comic curve stroke
        g.setColour(theme.accent);
        g.strokePath(curvePath,
                     juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Anchor points
    auto drawDot = [&](float xNorm, float yNorm, juce::Colour col)
    {
        const float dotX = plotArea.getX() + xNorm * plotArea.getWidth();
        const float dotY = plotArea.getBottom() - yNorm * plotArea.getHeight();
        if (theme.minimalStyle)
        {
            g.setColour(col);
            g.fillEllipse(dotX - 2.8f, dotY - 2.8f, 5.6f, 5.6f);
            g.setColour(juce::Colours::white.withAlpha(0.85f));
            g.drawEllipse(dotX - 2.8f, dotY - 2.8f, 5.6f, 5.6f, 0.8f);
        }
        else
        {
            g.setColour(theme.isDark ? theme.panelEdge : ink);
            g.fillEllipse(dotX - 3.5f, dotY - 3.5f, 7.0f, 7.0f);
            g.setColour(col);
            g.fillEllipse(dotX - 2.0f, dotY - 2.0f, 4.0f, 4.0f);
        }
    };

    float midY = 0.5f;
    switch (currentCurve)
    {
        case VelocityCurve::logarithmic:
            midY = std::sqrt(0.5f);
            break;
        case VelocityCurve::exponential:
            midY = 0.25f;
            break;
        case VelocityCurve::sCurve:
            midY = 0.5f;
            break;
        case VelocityCurve::linear:
        default:
            midY = 0.5f;
            break;
    }

    drawDot(0.0f, 0.0f, juce::Colour(0xff2ecc71)); // Comic Green origin
    drawDot(0.5f, midY, juce::Colour(0xfff1c40f)); // Comic Yellow midpoint
    drawDot(1.0f, 1.0f, juce::Colour(0xffe74c3c)); // Comic Red peak
}

//==============================================================================
Editor::Editor(PluginProcessor &p) : processor(p)
{
    glorp::setUiTextScale(processor.getSettings().uiTextScale);
    theme = Theme::byIndex(processor.getSettings().themeIndex);
    glorp::setCleanStyleEnabled(theme.cleanStyle);
    glorp::setMinimalStyleEnabled(theme.minimalStyle);

    lookAndFeel = std::make_unique<GlorpLookAndFeel>();
    lookAndFeel->setTheme(theme);
    setLookAndFeel(lookAndFeel.get());

    addAndMakeVisible(kitView);
    addAndMakeVisible(scope);

    minimalGrid = std::make_unique<MinimalInstrumentGrid>();
    addChildComponent(*minimalGrid);
    minimalGrid->onCellClicked = [this](int logicalIdx, float velocity)
    {
        selectLogicalInstrument(logicalIdx);
        const int targetZone = (logicalIdx >= 0 && logicalIdx < static_cast<int>(logicalInstruments.size()))
                                   ? logicalInstruments[static_cast<size_t>(logicalIdx)].selectedZoneIndex
                                   : 0;
        selectZone(logicalIdx, targetZone, false);

        const int samplerIdx = getActiveSamplerIndex();
        if (samplerIdx >= 0)
        {
            const auto note = processor.getMidiMap().noteForInstrument(samplerIdx);
            const int midiNote = (note >= 0) ? note : 36;
            processor.getSampler().noteOn(
                samplerIdx, midiNote, velocity, processor.getSampler().currentSamplePosition());
        }
    };

    mixerView = std::make_unique<MixerView>(processor);
    addChildComponent(*mixerView);

    practiceView = std::make_unique<RecordPracticeView>(processor);
    addChildComponent(*practiceView);

    edrumWizard = std::make_unique<EDrumWizard>(processor);
    addChildComponent(*edrumWizard);
    edrumWizard->onClose = [this]
    {
        updateInstrumentDisplay();
        repaint();
    };

    buildHeaderMenu();
    buildControls();

    // Sound and animation when an instrument in the kit view is clicked
    kitView.onPieceHit = [this](KitPiece piece, float velocity)
    {
        int targetLogicalIdx = -1;
        for (size_t i = 0; i < logicalInstruments.size(); ++i)
        {
            if (logicalInstruments[i].piece == piece)
            {
                targetLogicalIdx = static_cast<int>(i);
                break;
            }
        }

        if (targetLogicalIdx >= 0)
        {
            selectLogicalInstrument(targetLogicalIdx);
            const int targetZone = (targetLogicalIdx < static_cast<int>(logicalInstruments.size()))
                                       ? logicalInstruments[targetLogicalIdx].selectedZoneIndex
                                       : 0;
            selectZone(targetLogicalIdx, targetZone, false);

            const int samplerIdx = getActiveSamplerIndex();
            if (samplerIdx >= 0)
            {
                const auto note = processor.getMidiMap().noteForInstrument(samplerIdx);
                const int midiNote = (note >= 0) ? note : 36;

                const auto instName = processor.getSampler().instrumentName(samplerIdx);
                processor.getSampler().noteOn(
                    samplerIdx, midiNote, velocity, processor.getSampler().currentSamplePosition());

                scope.hitReceived(instName, piece, midiNote, velocity);
            }

            kitView.triggerHitForPiece(piece, velocity);
        }
    };

    kitView.onPieceClicked = [this](KitPiece piece)
    {
        for (size_t i = 0; i < logicalInstruments.size(); ++i)
        {
            if (logicalInstruments[i].piece == piece)
            {
                selectLogicalInstrument(static_cast<int>(i));
                const int targetZone = logicalInstruments[i].selectedZoneIndex;
                selectZone(static_cast<int>(i), targetZone, false);
                break;
            }
        }
    };

    kitView.onDynamicPieceHit = [this](int dynamicIndex, const juce::String &pieceName, float velocity)
    {
        int targetLogicalIdx = -1;
        if (dynamicIndex >= 0 && dynamicIndex < static_cast<int>(logicalInstruments.size())
            && logicalInstruments[dynamicIndex].name.equalsIgnoreCase(pieceName))
        {
            targetLogicalIdx = dynamicIndex;
        }

        if (targetLogicalIdx < 0)
        {
            for (size_t i = 0; i < logicalInstruments.size(); ++i)
            {
                if (logicalInstruments[i].name.equalsIgnoreCase(pieceName))
                {
                    targetLogicalIdx = static_cast<int>(i);
                    break;
                }
            }
        }

        if (targetLogicalIdx < 0 && dynamicIndex >= 0 && dynamicIndex < static_cast<int>(logicalInstruments.size()))
            targetLogicalIdx = dynamicIndex;

        if (targetLogicalIdx >= 0)
        {
            selectLogicalInstrument(targetLogicalIdx);
            const int targetZone = (targetLogicalIdx < static_cast<int>(logicalInstruments.size()))
                                       ? logicalInstruments[targetLogicalIdx].selectedZoneIndex
                                       : 0;
            selectZone(targetLogicalIdx, targetZone, false);

            const int samplerIdx = getActiveSamplerIndex();
            if (samplerIdx >= 0)
            {
                const auto note = processor.getMidiMap().noteForInstrument(samplerIdx);
                const int midiNote = (note >= 0) ? note : 36;

                const auto instName = processor.getSampler().instrumentName(samplerIdx);
                processor.getSampler().noteOn(
                    samplerIdx, midiNote, velocity, processor.getSampler().currentSamplePosition());

                scope.hitReceived(instName, logicalInstruments[targetLogicalIdx].piece, midiNote, velocity);
            }
        }
    };

    kitView.onDynamicPieceClicked = [this](int dynamicIndex, const juce::String &pieceName)
    {
        int targetLogicalIdx = -1;
        if (dynamicIndex >= 0 && dynamicIndex < static_cast<int>(logicalInstruments.size())
            && logicalInstruments[dynamicIndex].name.equalsIgnoreCase(pieceName))
        {
            targetLogicalIdx = dynamicIndex;
        }
        if (targetLogicalIdx < 0)
        {
            for (size_t i = 0; i < logicalInstruments.size(); ++i)
            {
                if (logicalInstruments[i].name.equalsIgnoreCase(pieceName))
                {
                    targetLogicalIdx = static_cast<int>(i);
                    break;
                }
            }
        }
        if (targetLogicalIdx < 0 && dynamicIndex >= 0 && dynamicIndex < static_cast<int>(logicalInstruments.size()))
            targetLogicalIdx = dynamicIndex;

        if (targetLogicalIdx >= 0)
        {
            selectLogicalInstrument(targetLogicalIdx);
            const int targetZone = logicalInstruments[targetLogicalIdx].selectedZoneIndex;
            selectZone(targetLogicalIdx, targetZone, false);
        }
    };

    processor.addListener(this);
    logo = logoDrawable();

    kitView.setMouseClickGrabsKeyboardFocus(false);
    scope.setInterceptsMouseClicks(false, false);
    setWantsKeyboardFocus(true);
    setOpaque(true);

    setSize(processor.getSettings().editorWidth, processor.getSettings().editorHeight);

    kitChanged();
    applyTheme(theme);
    updateOpenGlAttachment();
    startTimerHz(30);
}

Editor::~Editor()
{
    if (openGlContext.isAttached())
        openGlContext.detach();
    stopTimer();
    processor.removeListener(this);

    if (attachedStandaloneWindow != nullptr && &attachedStandaloneWindow->getLookAndFeel() == lookAndFeel.get())
        attachedStandaloneWindow->setLookAndFeel(nullptr);
    attachedStandaloneWindow = nullptr;

    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone
        && &juce::LookAndFeel::getDefaultLookAndFeel() == lookAndFeel.get())
    {
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    }

    setLookAndFeel(nullptr);
}

void Editor::syncTopLevelWindowTheme()
{
    if (lookAndFeel == nullptr)
        return;

    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        juce::LookAndFeel::setDefaultLookAndFeel(lookAndFeel.get());

    if (processor.isStandaloneApp())
    {
        if (auto *dw = dynamic_cast<juce::DocumentWindow *>(getTopLevelComponent()))
        {
            dw->setBackgroundColour(theme.background);
            if (&dw->getLookAndFeel() != lookAndFeel.get())
            {
                dw->setLookAndFeel(lookAndFeel.get());
                attachedStandaloneWindow = dw;
            }
            else
            {
                dw->sendLookAndFeelChange();
            }
            dw->repaint();
        }
    }
}

void Editor::parentHierarchyChanged()
{
    updateOpenGlAttachment();
    syncTopLevelWindowTheme();

    if (auto *top = getTopLevelComponent())
    {
        auto icon = juce::ImageFileFormat::loadFrom(GlorpAssets::glorpdrums_icon_png,
                                                    (size_t) GlorpAssets::glorpdrums_icon_pngSize);
        if (icon.isValid())
        {
            if (auto *dw = dynamic_cast<juce::DocumentWindow *>(top))
                dw->setIcon(icon);
            if (auto *peer = top->getPeer())
            {
                peer->setIcon(icon);
                windowIconApplied = true;
            }
        }
    }
}

void Editor::updateOpenGlAttachment()
{
    const bool wantGl = processor.getSettings().openGlEnabled && (getPeer() != nullptr);
    if (wantGl)
    {
        if (!openGlContext.isAttached())
        {
            openGlContext.setComponentPaintingEnabled(true);
            openGlContext.setContinuousRepainting(false);
            openGlContext.attachTo(*this);
        }
    }
    else
    {
        if (openGlContext.isAttached())
            openGlContext.detach();
    }
}

void Editor::setOpenGlEnabled(bool enabled)
{
    auto &settings = processor.getSettings();
    settings.openGlEnabled = enabled;
    settings.markDirty();
    settings.saveIfChanged();
    updateOpenGlAttachment();
    repaint();
}

bool Editor::isOpenGlEnabled() const noexcept
{
    return processor.getSettings().openGlEnabled;
}

void Editor::rebuildLogoCache()
{
    if (logo == nullptr)
    {
        cachedLogoImage = juce::Image();
        return;
    }

    cachedLogoImage = juce::Image(juce::Image::ARGB, 124, 96, true);
    juce::Graphics g(cachedLogoImage);
    logo->drawWithin(g,
                     juce::Rectangle<float>(0.0f, 0.0f, 124.0f, 96.0f),
                     juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid,
                     1.0f);
}

void Editor::applyTheme(const Theme &newTheme)
{
    theme = newTheme;
    glorp::setCleanStyleEnabled(theme.cleanStyle);
    glorp::setMinimalStyleEnabled(theme.minimalStyle);

    if (lookAndFeel != nullptr)
        lookAndFeel->setTheme(theme);

    logo = logoDrawable();
    if (logo != nullptr && theme.isDark)
    {
        logo->replaceColour(juce::Colours::black, theme.ink);
        logo->replaceColour(juce::Colour(0xff000000), theme.ink);
    }
    rebuildLogoCache();

    kitSelectorButton.setTheme(theme);
    instSelectorButton.setTheme(theme);
    outBusButton.setTheme(theme);
    instLearnButton.setTheme(theme);
    instAddNoteButton.setTheme(theme);
    instCurveButton.setTheme(theme);
    instCurvePreview.setTheme(theme);
    for (auto &zb : zoneButtons)
        if (zb != nullptr)
            zb->setTheme(theme);
    for (auto &nc : noteChipButtons)
        if (nc != nullptr)
            nc->setTheme(theme);

    homeTabButton.setTheme(theme);
    viewToggleButton.setTheme(theme);
    practiceToggleButton.setTheme(theme);
    fileButton.setTheme(theme);
    presetsButton.setTheme(theme);
    midiButton.setTheme(theme);
    settingsButton.setTheme(theme);
    minimalThemeToggleButton.setTheme(theme);

    if (instVolumeKnob != nullptr)
    {
        instVolumeKnob->setTheme(theme);
        instVolumeKnob->setAccentColour(theme.accent);
    }
    if (instPanKnob != nullptr)
    {
        instPanKnob->setTheme(theme);
        instPanKnob->setAccentColour(theme.cymbal);
        instPanKnob->setBipolar(true);
    }
    if (instPitchKnob != nullptr)
    {
        instPitchKnob->setTheme(theme);
        instPitchKnob->setAccentColour(theme.accentAlt);
        instPitchKnob->setBipolar(true);
    }
    if (instDynamicsKnob != nullptr)
    {
        instDynamicsKnob->setTheme(theme);
        instDynamicsKnob->setAccentColour(theme.accentWarm);
    }
    if (masterVolumeKnob != nullptr)
    {
        masterVolumeKnob->setTheme(theme);
        masterVolumeKnob->setAccentColour(theme.accent);
    }

    kitView.setTheme(theme);
    if (minimalGrid != nullptr)
        minimalGrid->setTheme(theme);
    scope.setTheme(theme);

    if (mixerView != nullptr)
        mixerView->setTheme(theme);

    if (practiceView != nullptr)
        practiceView->applyTheme(theme);

    sendLookAndFeelChange();
    syncTopLevelWindowTheme();

    // Re-apply visibility constraints (e.g. hiding kitView & scope in Minimal mode)
    setViewMode(currentView);
}

void Editor::applyTextScale(float newScale)
{
    auto &settings = processor.getSettings();
    settings.uiTextScale = juce::jlimit(0.85f, 1.35f, newScale);
    settings.markDirty();
    settings.saveIfChanged();

    glorp::setUiTextScale(settings.uiTextScale);

    kitView.setTheme(theme);
    scope.setTheme(theme);
    if (mixerView != nullptr)
        mixerView->setTheme(theme);
    if (practiceView != nullptr)
        practiceView->applyTheme(theme);
    if (edrumWizard != nullptr)
        edrumWizard->repaint();

    if (lookAndFeel != nullptr)
    {
        lookAndFeel->setTheme(theme);
        sendLookAndFeelChange();
    }

    resized();
    repaint();
}

void Editor::refreshHeaderButtonLabels()
{
    const bool isKit = (currentView == EditorView::kitView);
    const bool isMixer = (currentView == EditorView::mixerView);
    const bool isPractice = (currentView == EditorView::practiceView);

    homeTabButton.setVisible(theme.minimalStyle);
    minimalThemeToggleButton.setVisible(theme.minimalStyle);

    if (theme.minimalStyle)
    {
        homeTabButton.setButtonText("HOME");
        homeTabButton.setActive(isKit);
        viewToggleButton.setButtonText("MIXER");
        viewToggleButton.setActive(isMixer);
        practiceToggleButton.setButtonText("PRACTICE");
        practiceToggleButton.setActive(isPractice);
    }
    else
    {
        viewToggleButton.setButtonText(isKit ? "MIXER VIEW" : "KIT VIEW");
        viewToggleButton.setActive(isMixer);
        practiceToggleButton.setButtonText("PRACTICE");
        practiceToggleButton.setActive(isPractice);
    }
}

void Editor::setViewMode(EditorView mode)
{
    currentView = mode;
    const bool isKit = (currentView == EditorView::kitView);
    const bool isMixer = (currentView == EditorView::mixerView);
    const bool isPractice = (currentView == EditorView::practiceView);
    const bool isMinimal = theme.minimalStyle;

    if (edrumWizard != nullptr)
        edrumWizard->close();

    refreshHeaderButtonLabels();

    kitView.setVisible(isKit && !isMinimal);
    if (minimalGrid != nullptr)
        minimalGrid->setVisible(isKit && isMinimal);
    kitSelectorButton.setVisible(isKit);
    instSelectorButton.setVisible(isKit);
    outBusButton.setVisible(isKit);
    for (auto &z : zoneButtons)
        z->setVisible(isKit);

    if (instVolumeKnob != nullptr)
        instVolumeKnob->setVisible(isKit);
    if (instPanKnob != nullptr)
        instPanKnob->setVisible(isKit);
    if (instPitchKnob != nullptr)
        instPitchKnob->setVisible(isKit);
    if (instDynamicsKnob != nullptr)
        instDynamicsKnob->setVisible(isKit);

    instCurveButton.setVisible(isKit);
    instCurvePreview.setVisible(isKit);
    instLearnButton.setVisible(isKit);
    instAddNoteButton.setVisible(isKit);
    for (auto &nc : noteChipButtons)
        nc->setVisible(isKit);
    scope.setVisible(!isMinimal && (isKit || isPractice));
    if (masterVolumeKnob != nullptr)
        masterVolumeKnob->setVisible(isKit);

    if (mixerView != nullptr)
    {
        mixerView->setVisible(isMixer);
        if (isMixer)
            mixerView->refreshChannels();
    }

    if (practiceView != nullptr)
    {
        practiceView->setVisible(isPractice);
    }

    resized();
    repaint();
}

bool Editor::keyPressed(const juce::KeyPress &key)
{
    // Developer toggle shortcut: Ctrl + Shift + E or Cmd + Shift + E
    if (key.getModifiers().isCommandDown() && key.getModifiers().isShiftDown()
        && (key.getKeyCode() == 'E' || key.getKeyCode() == 'e'))
    {
        kitView.setEditMode(!kitView.isEditMode());
        return true;
    }

    if (currentView == EditorView::practiceView && practiceView != nullptr)
    {
        if (practiceView->keyPressed(key))
            return true;
    }

    return false;
}

void Editor::mouseDown(const juce::MouseEvent &e)
{
    // Developer gesture: Alt-click or triple-click the top-left Glorp Logo/Title to toggle WYSIWYG edit mode
    const auto logoTarget = juce::Rectangle<float>(24.0f, 8.0f, 220.0f, 54.0f);
    if (logoTarget.contains(e.position) && (e.mods.isAltDown() || e.getNumberOfClicks() >= 3))
    {
        kitView.setEditMode(!kitView.isEditMode());
        return;
    }
}

bool Editor::isInterestedInFileDrag(const juce::StringArray &files)
{
    for (const auto &f : files)
    {
        const auto ext = juce::File(f).getFileExtension().toLowerCase();
        if (ext == ".glorpkit" || ext == ".zip" || ext == ".xml")
            return true;
    }
    return false;
}

void Editor::filesDropped(const juce::StringArray &files, int /*x*/, int /*y*/)
{
    for (const auto &f : files)
    {
        const auto ext = juce::File(f).getFileExtension().toLowerCase();
        if (ext == ".glorpkit" || ext == ".zip" || ext == ".xml")
        {
            processor.loadKit(f);
            break;
        }
    }
}

//==============================================================================
void Editor::buildHeaderMenu()
{
    addChildComponent(homeTabButton);
    addAndMakeVisible(viewToggleButton);
    addAndMakeVisible(practiceToggleButton);
    addAndMakeVisible(fileButton);
    addAndMakeVisible(presetsButton);
    addAndMakeVisible(midiButton);
    addAndMakeVisible(settingsButton);
    addChildComponent(minimalThemeToggleButton);

    homeTabButton.onClick = [this] { setViewMode(EditorView::kitView); };

    viewToggleButton.onClick = [this]
    {
        if (theme.minimalStyle)
            setViewMode(EditorView::mixerView);
        else
            setViewMode(currentView == EditorView::mixerView ? EditorView::kitView : EditorView::mixerView);
    };

    practiceToggleButton.onClick = [this]
    {
        if (theme.minimalStyle)
            setViewMode(EditorView::practiceView);
        else
            setViewMode(currentView == EditorView::practiceView ? EditorView::kitView : EditorView::practiceView);
    };

    minimalThemeToggleButton.onClick = [this]
    {
        auto &settings = processor.getSettings();
        settings.themeIndex = (settings.themeIndex == 4) ? 5 : 4;
        settings.markDirty();
        settings.saveIfChanged();
        applyTheme(Theme::byIndex(settings.themeIndex));
        statusText = "Skin: " + Theme::skinName(settings.themeIndex);
        repaint();
    };

    auto showMenu = [this](juce::PopupMenu &m, juce::Component *target)
    {
        juce::PopupMenu::Options opts;
        opts = opts.withTargetComponent(target).withParentComponent(this);
        m.showMenuAsync(opts);
    };

    fileButton.onClick = [this, showMenu]
    {
        auto menu = buildFileMenu();
        showMenu(menu, &fileButton);
    };

    presetsButton.onClick = [this, showMenu]
    {
        auto menu = buildPresetsMenu();
        showMenu(menu, &presetsButton);
    };

    midiButton.onClick = [this, showMenu]
    {
        auto menu = buildMidiMenu();
        showMenu(menu, &midiButton);
    };

    settingsButton.onClick = [this, showMenu]
    {
        auto menu = buildSettingsMenu();
        showMenu(menu, &settingsButton);
    };
}

void Editor::promptLoadKitFile()
{
    auto chooser = std::make_shared<juce::FileChooser>("Select DrumKit (.glorpkit, .xml, .zip)",
                                                       juce::File::getSpecialLocation(juce::File::userHomeDirectory),
                                                       "*.glorpkit;*.xml;*.zip");

    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this, chooser](const juce::FileChooser &fc)
                         {
                             const auto chosen = fc.getResult();
                             if (chosen.existsAsFile())
                                 processor.loadKit(chosen.getFullPathName());
                         });
}

void Editor::openEDrumWizard()
{
    if (edrumWizard != nullptr)
    {
        edrumWizard->setBounds(getLocalBounds());
        edrumWizard->open();
        edrumWizard->toFront(true);
    }
}

juce::PopupMenu Editor::buildFileMenu()
{
    juce::PopupMenu menu;

    menu.addItem("Load DrumKit (.glorpkit, .xml)...", [this] { promptLoadKitFile(); });

    menu.addSeparator();

    // Discovered drumkits list
    const auto &kitList = processor.getKitList();
    if (!kitList.empty())
    {
        juce::PopupMenu kitsSubmenu;
        for (const auto &entry : kitList)
        {
            const juce::String path(entry.drumkitPath);
            const bool isCurrent = (processor.getSettings().lastKitPath == path);
            kitsSubmenu.addItem(entry.displayName, true, isCurrent, [this, path] { processor.loadKit(path); });
        }
        menu.addSubMenu("Available Kits", kitsSubmenu);
    }

    // Recent kits list
    const auto &recents = processor.getSettings().recentKits;
    if (!recents.isEmpty())
    {
        juce::PopupMenu recentsSubmenu;
        for (int i = 0; i < recents.size(); ++i)
        {
            const auto path = recents[i];
            const auto name = juce::File(path).getFileName();
            recentsSubmenu.addItem(name, [this, path] { processor.loadKit(path); });
        }
        menu.addSubMenu("Recent Kits", recentsSubmenu);
    }

    menu.addSeparator();

    menu.addItem("Add Kit Folder...",
                 [this]
                 {
                     auto chooser = std::make_shared<juce::FileChooser>(
                         "Select Folder Containing DrumKits",
                         juce::File::getSpecialLocation(juce::File::userHomeDirectory));

                     chooser->launchAsync(juce::FileBrowserComponent::openMode
                                              | juce::FileBrowserComponent::canSelectDirectories,
                                          [this, chooser](const juce::FileChooser &fc)
                                          {
                                              const auto chosen = fc.getResult();
                                              if (chosen.isDirectory())
                                              {
                                                  processor.getSettings().addKitPath(chosen.getFullPathName());
                                                  processor.getSettings().saveIfChanged();
                                                  processor.refreshKitList();
                                                  kitChanged();
                                              }
                                          });
                 });

    menu.addSeparator();

    const bool multiOut = processor.getSampler().isMultiOutMode();
    menu.addItem("Multi-Output Mode (16 Stems)",
                 true,
                 multiOut,
                 [this, multiOut]
                 {
                     processor.getSampler().setMultiOutMode(!multiOut);
                     statusText = (!multiOut) ? "Multi-out mode active (16 stereo buses)"
                                              : "Stereo mix mode active (all to 1-2)";
                     repaint();
                 });

    menu.addSeparator();
    menu.addItem("Panic (All Notes Off)", [this] { processor.getSampler().allNotesOff(); });

    return menu;
}

juce::PopupMenu Editor::buildPresetsMenu()
{
    juce::PopupMenu menu;
    const auto presets = MidiMap::availablePresets();
    bool addedUserSection = false;

    for (const auto &preset : presets)
    {
        if (!preset.isBuiltIn && !addedUserSection)
        {
            menu.addSeparator();
            addedUserSection = true;
        }

        const bool isCurrent = (processor.getSettings().lastMapPreset == preset.name);
        menu.addItem(preset.name,
                     true,
                     isCurrent,
                     [this, preset]
                     {
                         processor.applyMapPreset(preset.name);
                         updateInstrumentDisplay();
                         statusText = "Applied preset: " + preset.name;
                         repaint();
                     });
    }

    menu.addSeparator();

    menu.addItem("Save Current Map As...", [this] { promptSaveMapPreset(); });

    menu.addItem("Rescan Presets",
                 [this]
                 {
                     statusText = "Presets rescanned";
                     repaint();
                 });

    return menu;
}

void Editor::promptSaveMapPreset()
{
    auto *alert = new juce::AlertWindow(
        "Save MIDI Map Preset", "Enter a name for this MIDI mapping preset:", juce::AlertWindow::QuestionIcon, this);
    alert->setLookAndFeel(&getLookAndFeel());
    alert->addTextEditor("presetName", processor.suggestedPresetSaveName(), "Preset Name");
    alert->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    alert->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));

    juce::Component::SafePointer<Editor> safeThis(this);
    alert->enterModalState(true,
                           juce::ModalCallbackFunction::create(
                               [safeThis, alert](int result)
                               {
                                   if (result == 1 && safeThis != nullptr)
                                   {
                                       const auto name = alert->getTextEditorContents("presetName").trim();
                                       if (name.isNotEmpty())
                                       {
                                           const auto savedPath = safeThis->processor.saveCustomMapPreset(name);
                                           if (savedPath.isNotEmpty())
                                           {
                                               safeThis->updateInstrumentDisplay();
                                               safeThis->statusText = "Saved preset '" + name + "'";
                                               safeThis->repaint();
                                           }
                                       }
                                   }
                                   delete alert;
                               }));
}

juce::PopupMenu Editor::buildMidiMenu()
{
    juce::PopupMenu menu;
    auto &map = processor.getMidiMap();

    menu.addItem("E-Drum Setup Wizard...", [this] { openEDrumWizard(); });
    menu.addSeparator();

    const bool continuousCC4 = (processor.getSampler().getHiHatMode() == HiHatMode::continuousCC4);
    menu.addItem("Hi-Hat: Continuous CC#4 (E-Drum Crossfade)",
                 true,
                 continuousCC4,
                 [this]
                 {
                     processor.getSampler().setHiHatMode(HiHatMode::continuousCC4);
                     statusText = "Hi-Hat: Continuous CC#4 Mode active";
                     repaint();
                 });
    menu.addItem("Hi-Hat: Discrete Notes (DAW / Keyboard)",
                 true,
                 !continuousCC4,
                 [this]
                 {
                     processor.getSampler().setHiHatMode(HiHatMode::discreteNotes);
                     statusText = "Hi-Hat: Discrete Notes Mode active";
                     repaint();
                 });
    menu.addSeparator();

    menu.addItem("Panic (All Notes Off)", [this] { processor.getSampler().allNotesOff(); });
    menu.addSeparator();

    if (map.isLearning())
        menu.addItem("Cancel MIDI Learn",
                     [this]
                     {
                         processor.getMidiMap().cancelLearn();
                         learningInstrument = -1;
                         updateInstrumentDisplay();
                     });

    menu.addItem("Clear Note Map",
                 [this]
                 {
                     processor.getMidiMap().clearAssignments();
                     updateInstrumentDisplay();
                 });

    menu.addItem("Clear All MIDI Bindings",
                 [this]
                 {
                     processor.getMidiMap().clearBindings();
                     statusText = "MIDI bindings cleared";
                 });

    return menu;
}

juce::PopupMenu Editor::buildSettingsMenu()
{
    juce::PopupMenu menu;

    if (processor.isStandaloneApp())
    {
        menu.addItem("Audio / MIDI Device Options...",
                     [this]
                     {
                         std::function<juce::Button *(juce::Component *)> findOptionsBtn =
                             [&](juce::Component *comp) -> juce::Button *
                         {
                             if (comp == nullptr)
                                 return nullptr;
                             if (auto *btn = dynamic_cast<juce::Button *>(comp))
                                 if (btn->getButtonText() == "Options" || btn->getName() == "Options")
                                     return btn;
                             for (int i = 0; i < comp->getNumChildComponents(); ++i)
                                 if (auto *found = findOptionsBtn(comp->getChildComponent(i)))
                                     return found;
                             return nullptr;
                         };

                         if (auto *btn = findOptionsBtn(getTopLevelComponent()))
                             btn->triggerClick();
                         else
                             juce::AlertWindow::showMessageBoxAsync(
                                 juce::AlertWindow::InfoIcon,
                                 "Audio / MIDI Settings",
                                 "Use the Standalone window's top-left Options button to configure Audio & MIDI.",
                                 "OK",
                                 this);
                     });
        menu.addSeparator();
    }

    {
        juce::PopupMenu skinMenu;
        const int curThemeIdx = processor.getSettings().themeIndex;
        for (int i = 0; i < Theme::numSkins(); ++i)
        {
            skinMenu.addItem(Theme::skinName(i),
                             true,
                             curThemeIdx == i,
                             [this, i]
                             {
                                 auto &settings = processor.getSettings();
                                 settings.themeIndex = i;
                                 settings.markDirty();
                                 settings.saveIfChanged();
                                 applyTheme(Theme::byIndex(settings.themeIndex));
                                 statusText = "Skin: " + Theme::skinName(i);
                                 repaint();
                             });
        }
        menu.addSubMenu("Skin / Theme", skinMenu);
    }

    {
        juce::PopupMenu scaleMenu;
        struct ScaleOption
        {
            const char *label;
            float factor;
        };
        const ScaleOption options[] = {
            {"90% (Compact)", 0.90f},
            {"100% (Standard)", 1.00f},
            {"115% (Large)", 1.15f},
            {"130% (Extra Large)", 1.30f},
        };
        const float curScale = processor.getSettings().uiTextScale;
        for (const auto &opt : options)
        {
            const bool active = std::abs(curScale - opt.factor) < 0.025f;
            scaleMenu.addItem(opt.label,
                              true,
                              active,
                              [this, opt]
                              {
                                  applyTextScale(opt.factor);
                                  statusText = juce::String("Text scale: ") + opt.label;
                                  repaint();
                              });
        }
        menu.addSubMenu("Text Size (UI Scale)", scaleMenu);
    }

    const bool glEnabled = isOpenGlEnabled();
    menu.addItem("GPU Hardware Acceleration (OpenGL)",
                 true,
                 glEnabled,
                 [this, glEnabled]
                 {
                     setOpenGlEnabled(!glEnabled);
                     statusText = (!glEnabled) ? "OpenGL GPU rendering enabled" : "Software rendering active";
                     repaint();
                 });

    menu.addSeparator();
    menu.addItem("Reset All Instrument Controls",
                 [this]
                 {
                     processor.getSampler().resetInstrumentParams();
                     updateInstrumentDisplay();
                     repaint();
                 });

    menu.addItem(
        "Save / Open Debug Log...",
        [this]
        {
            auto &sampler = processor.getSampler();
            const auto &map = processor.getMidiMap();
            auto &engine = processor.getAudioEngine();

            juce::String report;
            report << "App Mode: " << (processor.isStandaloneApp() ? "Standalone" : "Plugin") << "\n"
                   << "OS: " << juce::SystemStats::getOperatingSystemName()
                   << " | Arch: " << (juce::SystemStats::isOperatingSystem64Bit() ? "x86_64/64-bit" : "32-bit") << "\n"
                   << "Sample Rate: " << juce::String(engine.getCurrentSampleRate(), 1) << " Hz"
                   << " | Block Size: " << juce::String(engine.getCurrentBlockSize()) << " samples\n"
                   << "OpenGL: " << (isOpenGlEnabled() ? "ON" : "OFF") << "\n"
                   << "Skin: " << Theme::skinName(processor.getSettings().themeIndex)
                   << " | Text Scale: " << juce::String(juce::roundToInt(glorp::getUiTextScale() * 100.0f)) << "%\n"
                   << "Window Size: " << juce::String(getWidth()) << "x" << juce::String(getHeight()) << "\n"
                   << "Hi-Hat Mode: "
                   << (sampler.getHiHatMode() == HiHatMode::continuousCC4 ? "Continuous CC#4" : "Discrete Notes")
                   << "\n"
                   << "Loaded Kit: " << processor.getCurrentKitPath() << " (" << juce::String(sampler.numInstruments())
                   << " instruments)\n"
                   << "Last Preset: " << processor.getSettings().lastMapPreset << "\n"
                   << "Instruments & MIDI Note Map:\n";

            for (int i = 0; i < sampler.numInstruments(); ++i)
            {
                const int note = map.noteForInstrument(i);
                report << "  [" << juce::String(i) << "] " << sampler.instrumentName(i) << " -> "
                       << (note >= 0 ? (juce::MidiMessage::getMidiNoteName(note, true, true, 3) + " (MIDI #"
                                        + juce::String(note) + ")")
                                     : juce::String("UNMAPPED"))
                       << "\n";
            }

            DebugLog::instance().writeDiagnosticReport(report);
            const auto logFile = DebugLog::instance().getLogFile();
            logFile.revealToUser();

            statusText = "Debug log saved: " + logFile.getFullPathName();
            repaint();

            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon,
                                                   "GlorpDrums Debug Log",
                                                   "Diagnostic snapshot and live MIDI log saved to:\n\n"
                                                       + logFile.getFullPathName()
                                                       + "\n\nAttach this file when reporting issues on GitHub.",
                                                   "OK",
                                                   this);
        });

    menu.addSeparator();
    menu.addItem("About GlorpDrums",
                 [this]
                 {
                     juce::AlertWindow::showMessageBoxAsync(
                         juce::AlertWindow::InfoIcon,
                         "GlorpDrums",
                         "GlorpDrums VSTi / LV2 Drum Plugin\n\nPlays DrumGizmo kits with natural WSOLA tuning,\n"
                         "interactive MIDI learn, and individual output buses.",
                         "OK",
                         this);
                 });

    return menu;
}

//==============================================================================
void Editor::buildControls()
{
    // Left Panel: Instrument Selector Button
    addAndMakeVisible(instSelectorButton);
    instSelectorButton.onClick = [this]
    {
        juce::PopupMenu menu;
        for (size_t i = 0; i < logicalInstruments.size(); ++i)
        {
            const auto &inst = logicalInstruments[i];
            menu.addItem(inst.name,
                         true,
                         static_cast<int>(i) == selectedLogicalIndex,
                         [this, i]
                         {
                             selectLogicalInstrument(static_cast<int>(i));
                             selectZone(static_cast<int>(i), 0, false);
                         });
        }

        juce::PopupMenu::Options opts;
        opts = opts.withTargetComponent(&instSelectorButton).withParentComponent(this);
        menu.showMenuAsync(opts);
    };

    // Kit Selector Dropdown Button (centered above drum kit graphic)
    addAndMakeVisible(kitSelectorButton);
    kitSelectorButton.onClick = [this]
    {
        juce::PopupMenu menu;
        const auto &kitList = processor.getKitList();
        const auto currentPath = processor.getCurrentKitPath();

        menu.addSectionHeader("AVAILABLE KITS");
        bool hasKits = false;
        for (const auto &entry : kitList)
        {
            if (!entry.valid)
                continue;

            hasKits = true;
            const juce::String path(entry.drumkitPath);
            const bool isCurrent = (path == currentPath);
            menu.addItem(entry.displayName, true, isCurrent, [this, path] { processor.loadKit(path); });
        }

        if (!hasKits)
            menu.addItem("(No kits found in scan folders)", false, false, nullptr);

        menu.addSeparator();
        menu.addItem("Browse for DrumKit (.glorpkit, .xml)...", [this] { promptLoadKitFile(); });

        menu.addItem("Rescan Kit Folders",
                     [this]
                     {
                         processor.refreshKitList();
                         kitChanged();
                     });

        juce::PopupMenu::Options opts;
        opts = opts.withTargetComponent(&kitSelectorButton).withParentComponent(this);
        menu.showMenuAsync(opts);
    };

    // Left Panel: Output Bus Selector Button
    addAndMakeVisible(outBusButton);
    outBusButton.onClick = [this]
    {
        if (logicalInstruments.empty() || selectedLogicalIndex < 0
            || selectedLogicalIndex >= static_cast<int>(logicalInstruments.size()))
            return;

        auto &inst = logicalInstruments[selectedLogicalIndex];
        juce::PopupMenu menu;

        for (int b = 0; b < 16; ++b)
        {
            const juce::String busLabel = "Out " + juce::String(b * 2 + 1) + "/" + juce::String(b * 2 + 2)
                                          + (b == 0 ? " (Main / Stereo Mix)" : "");
            menu.addItem(
                busLabel,
                true,
                b == inst.outputBus,
                [this, b]
                {
                    if (selectedLogicalIndex >= 0 && selectedLogicalIndex < static_cast<int>(logicalInstruments.size()))
                    {
                        auto &currentInst = logicalInstruments[selectedLogicalIndex];
                        currentInst.outputBus = b;
                        outBusButton.setBusIndex(b);

                        for (const auto &z : currentInst.zones)
                        {
                            processor.getSampler().setInstrumentBus(z.samplerIndex, b);
                            if (auto *p = processor.findParameter("inst" + juce::String(z.samplerIndex) + ".bus"))
                                p->setValueNotifyingHost(static_cast<float>(b) / 15.0f);
                        }
                        statusText = currentInst.name + " routed to Out " + juce::String(b * 2 + 1) + "/"
                                     + juce::String(b * 2 + 2);
                        repaint();
                    }
                });
        }

        juce::PopupMenu::Options opts;
        opts = opts.withTargetComponent(&outBusButton).withParentComponent(this);
        menu.showMenuAsync(opts);
    };

    // Left Panel: 4 Knobs (2x2 Grid)
    instVolumeKnob = std::make_unique<Knob>("VOLUME");
    instVolumeKnob->setDoubleClickReturnValue(true, 0.5);
    addAndMakeVisible(*instVolumeKnob);

    instPanKnob = std::make_unique<Knob>("PAN");
    instPanKnob->setDoubleClickReturnValue(true, 0.5);
    addAndMakeVisible(*instPanKnob);

    instPitchKnob = std::make_unique<Knob>("PITCH");
    instPitchKnob->setDoubleClickReturnValue(true, 0.5);
    addAndMakeVisible(*instPitchKnob);

    instDynamicsKnob = std::make_unique<Knob>("DYNAMICS");
    instDynamicsKnob->setDoubleClickReturnValue(true, 0.5);
    addAndMakeVisible(*instDynamicsKnob);

    // Left Panel: Velocity Curve Button & DrumGizmo-style Curve Preview
    addAndMakeVisible(instCurveButton);
    addAndMakeVisible(instCurvePreview);
    instCurvePreview.onClick = [this] { instCurveButton.triggerClick(); };
    instCurveButton.onClick = [this]
    {
        const int samplerIdx = getActiveSamplerIndex();
        if (samplerIdx < 0)
            return;

        const auto currentParams = processor.getSampler().getInstrumentParams(samplerIdx);
        juce::PopupMenu menu;
        menu.addSectionHeader("VELOCITY RESPONSE");
        menu.addItem("Linear (1:1 Natural)",
                     true,
                     currentParams.velocityCurve == VelocityCurve::linear,
                     [this, samplerIdx]
                     {
                         auto p = processor.getSampler().getInstrumentParams(samplerIdx);
                         p.velocityCurve = VelocityCurve::linear;
                         processor.getSampler().setInstrumentParams(samplerIdx, p);
                         updateInstrumentDisplay();
                     });
        menu.addItem("Logarithmic (Boost Soft Hits)",
                     true,
                     currentParams.velocityCurve == VelocityCurve::logarithmic,
                     [this, samplerIdx]
                     {
                         auto p = processor.getSampler().getInstrumentParams(samplerIdx);
                         p.velocityCurve = VelocityCurve::logarithmic;
                         processor.getSampler().setInstrumentParams(samplerIdx, p);
                         updateInstrumentDisplay();
                     });
        menu.addItem("Exponential (Tight / Hard Hits)",
                     true,
                     currentParams.velocityCurve == VelocityCurve::exponential,
                     [this, samplerIdx]
                     {
                         auto p = processor.getSampler().getInstrumentParams(samplerIdx);
                         p.velocityCurve = VelocityCurve::exponential;
                         processor.getSampler().setInstrumentParams(samplerIdx, p);
                         updateInstrumentDisplay();
                     });
        menu.addItem("S-Curve (Enhanced Mid-Dynamics)",
                     true,
                     currentParams.velocityCurve == VelocityCurve::sCurve,
                     [this, samplerIdx]
                     {
                         auto p = processor.getSampler().getInstrumentParams(samplerIdx);
                         p.velocityCurve = VelocityCurve::sCurve;
                         processor.getSampler().setInstrumentParams(samplerIdx, p);
                         updateInstrumentDisplay();
                     });

        juce::PopupMenu::Options opts;
        opts = opts.withTargetComponent(&instCurveButton).withParentComponent(this);
        menu.showMenuAsync(opts);
    };

    // Left Panel: Learn (Replace Primary) & + Add Note Buttons
    addAndMakeVisible(instLearnButton);
    instLearnButton.setLabels("LEARN", "HIT PAD...");
    instLearnButton.onClick = [this]
    {
        const int samplerIdx = getActiveSamplerIndex();
        if (samplerIdx >= 0)
            armLearn(samplerIdx, false);
    };

    addAndMakeVisible(instAddNoteButton);
    instAddNoteButton.setLabels("+ ADD", "HIT PAD...");
    instAddNoteButton.onClick = [this]
    {
        const int samplerIdx = getActiveSamplerIndex();
        if (samplerIdx >= 0)
            armLearn(samplerIdx, true);
    };

    // Bottom-Right: Master Volume Knob
    masterVolumeKnob = std::make_unique<Knob>("VOLUME");
    if (auto *p = processor.findParameter("masterLevel"))
    {
        masterVolumeKnob->setDoubleClickReturnValue(true, 0.8);
        masterVolumeKnob->attachToParameter(p);
    }
    addAndMakeVisible(*masterVolumeKnob);

    bindInstrumentKnobs();
    updateInstrumentDisplay();
}

void Editor::buildLogicalInstruments()
{
    logicalInstruments.clear();
    const auto &sampler = processor.getSampler();
    const int count = sampler.numInstruments();

    if (count == 0)
    {
        LogicalInstrument dummy;
        dummy.name = "SNARE";
        dummy.piece = KitPiece::snare;
        dummy.zones.push_back({0, "Snare"});
        logicalInstruments.push_back(dummy);
        rebuildZoneButtons();
        return;
    }

    if (processor.getCurrentKit().isNativeGlorpKit)
    {
        for (const auto &p : processor.getCurrentKit().logicalPieces)
        {
            LogicalInstrument li;
            li.name = juce::String(p.name);
            li.piece = DrumKitView::pieceForName(p.name);
            if (li.piece == KitPiece::count)
                li.piece = DrumKitView::pieceForName(p.id);
            if (li.piece == KitPiece::count)
                li.piece = DrumKitView::pieceForName(p.graphic);
            li.outputBus = p.outputBus;
            for (const auto &z : p.zones)
                li.zones.push_back({z.samplerIndex, juce::String(z.name)});
            logicalInstruments.push_back(std::move(li));
        }
        selectedLogicalIndex = juce::jlimit(0, static_cast<int>(logicalInstruments.size()) - 1, selectedLogicalIndex);
        rebuildZoneButtons();
        return;
    }

    const auto parseParent = [](const juce::String &rawName) -> std::pair<juce::String, juce::String>
    {
        const auto trimmed = rawName.trim();
        if (trimmed.isEmpty())
            return {"Drum", "Drum"};

        // 1. Specific multi-zone snare pieces
        if (trimmed.equalsIgnoreCase("RimClick") || trimmed.equalsIgnoreCase("CrossStick")
            || trimmed.equalsIgnoreCase("Rimshot") || trimmed.equalsIgnoreCase("SnareRimShot")
            || trimmed.equalsIgnoreCase("SnareRim") || trimmed.equalsIgnoreCase("SnareRest")
            || trimmed.startsWithIgnoreCase("Snare"))
        {
            juce::String zone = trimmed;
            if (zone.startsWithIgnoreCase("Snare") && zone.length() > 5)
                zone = zone.substring(5);
            return {"Snare", zone};
        }

        // 2. Toms with numbers and zones (Tom1Head, Tom1Rim, Tom2Head, Tom2Rim, FTomHead, FTomRim)
        if (trimmed.startsWithIgnoreCase("Tom1"))
        {
            juce::String zone = trimmed.length() > 4 ? trimmed.substring(4) : "Tom1";
            return {"Tom 1", zone};
        }
        if (trimmed.startsWithIgnoreCase("Tom2"))
        {
            juce::String zone = trimmed.length() > 4 ? trimmed.substring(4) : "Tom2";
            return {"Tom 2", zone};
        }
        if (trimmed.startsWithIgnoreCase("FTom") || trimmed.startsWithIgnoreCase("FloorTom"))
        {
            juce::String zone = trimmed;
            if (zone.startsWithIgnoreCase("FloorTom") && zone.length() > 8)
                zone = zone.substring(8);
            else if (zone.startsWithIgnoreCase("FTom") && zone.length() > 4)
                zone = zone.substring(4);
            return {"Floor Tom", zone};
        }

        // 3. Crash 1 and Crash 2 with zones (Crash1Edge, Crash1Bow, Crash1Choke, Crash2Edge, etc.)
        if (trimmed.startsWithIgnoreCase("Crash1"))
        {
            juce::String zone = trimmed.length() > 6 ? trimmed.substring(6) : "Crash1";
            return {"Crash 1", zone};
        }
        if (trimmed.startsWithIgnoreCase("Crash2"))
        {
            juce::String zone = trimmed.length() > 6 ? trimmed.substring(6) : "Crash2";
            return {"Crash 2", zone};
        }

        // 4. Ride with zones (RideBow, RideBell, RideEdge, RideChoke, RideRBell, RideR)
        if (trimmed.startsWithIgnoreCase("RideR") && trimmed.length() > 5)
            return {"RideR", trimmed.substring(5)};
        if (trimmed.startsWithIgnoreCase("Ride") && trimmed.length() > 4 && !trimmed.equalsIgnoreCase("RideR"))
            return {"Ride", trimmed.substring(4)};

        // 5. Hihat with zones (HihatClosed, HihatSemiOpen, HihatOpen, HihatPedal)
        if (trimmed.startsWithIgnoreCase("Hihat") && trimmed.length() > 5)
            return {"Hihat", trimmed.substring(5)};

        // 6. If name ends with digit(s) (e.g. Tom1, Tom2, FTom1, FTom2) -> individual instrument
        const juce::juce_wchar lastChar = trimmed[trimmed.length() - 1];
        if (juce::CharacterFunctions::isDigit(lastChar))
            return {trimmed, trimmed};

        // 7. If starts with known L/R prefix (e.g. ChinaL, ChinaR, CrashL, CrashR, KDrumL, KDrumR, RideR, SplashL,
        // SplashR)
        const char *knownLR[] = {"ChinaL",
                                 "ChinaR",
                                 "CrashL",
                                 "CrashR",
                                 "KDrumL",
                                 "KDrumR",
                                 "RideL",
                                 "RideR",
                                 "SplashL",
                                 "SplashR",
                                 "KickL",
                                 "KickR",
                                 nullptr};
        for (int i = 0; knownLR[i] != nullptr; ++i)
        {
            if (trimmed.startsWithIgnoreCase(knownLR[i]))
            {
                juce::String parent = knownLR[i];
                juce::String zone = trimmed;
                if (zone.length() > parent.length())
                    zone = zone.substring(parent.length());
                return {parent, zone};
            }
        }

        // 8. Known base roots with multi-zones
        const char *knownRoots[] = {"Snare",
                                    "Hihat",
                                    "HiHat",
                                    "Ride",
                                    "Kick",
                                    "KDrum",
                                    "Crash",
                                    "China",
                                    "Splash",
                                    "Cowbell",
                                    "Tambourine",
                                    nullptr};
        for (int i = 0; knownRoots[i] != nullptr; ++i)
        {
            if (trimmed.startsWithIgnoreCase(knownRoots[i]))
            {
                juce::String parent = knownRoots[i];
                if (parent.equalsIgnoreCase("hihat"))
                    parent = "Hihat";
                juce::String zone = trimmed;
                if (zone.length() > parent.length())
                    zone = zone.substring(parent.length());
                return {parent, zone};
            }
        }

        // 9. Default: parent is trimmed
        return {trimmed, trimmed};
    };

    for (int i = 0; i < count; ++i)
    {
        const auto rawName = sampler.instrumentName(i);
        auto [parentName, zoneName] = parseParent(rawName);

        int matchIdx = -1;
        for (size_t k = 0; k < logicalInstruments.size(); ++k)
        {
            if (logicalInstruments[k].name.equalsIgnoreCase(parentName))
            {
                matchIdx = static_cast<int>(k);
                break;
            }
        }

        if (matchIdx < 0)
        {
            LogicalInstrument newInst;
            newInst.name = parentName;
            newInst.piece = DrumKitView::pieceForName(rawName);
            if (newInst.piece == KitPiece::count)
                newInst.piece = DrumKitView::pieceForName(parentName);
            newInst.outputBus = sampler.getInstrumentBus(i);
            newInst.zones.push_back({i, zoneName});
            logicalInstruments.push_back(newInst);
        }
        else
        {
            logicalInstruments[matchIdx].zones.push_back({i, zoneName});
            if (logicalInstruments[matchIdx].piece == KitPiece::count)
            {
                auto p = DrumKitView::pieceForName(rawName);
                if (p != KitPiece::count)
                    logicalInstruments[matchIdx].piece = p;
            }
        }
    }

    selectedLogicalIndex = juce::jlimit(0, static_cast<int>(logicalInstruments.size()) - 1, selectedLogicalIndex);
    rebuildZoneButtons();
    syncMinimalGridItems();
}

void Editor::syncMinimalGridItems()
{
    if (minimalGrid == nullptr)
        return;

    std::vector<MinimalInstrumentGrid::Item> gridItems;
    gridItems.reserve(logicalInstruments.size());

    for (size_t i = 0; i < logicalInstruments.size(); ++i)
    {
        const auto &inst = logicalInstruments[i];
        MinimalInstrumentGrid::Item item;
        item.name = inst.name;
        item.zoneCount = static_cast<int>(inst.zones.size());
        item.outputBus = inst.outputBus;

        int samplerIdx = -1;
        if (!inst.zones.empty())
        {
            const int zi = juce::jlimit(0, static_cast<int>(inst.zones.size()) - 1, inst.selectedZoneIndex);
            item.activeZoneName = inst.zones[static_cast<size_t>(zi)].zoneName;
            samplerIdx = inst.zones[static_cast<size_t>(zi)].samplerIndex;
        }

        if (samplerIdx >= 0)
        {
            const auto notes = processor.getMidiMap().notesForInstrument(samplerIdx);
            if (notes.empty())
            {
                item.midiNoteText = "--";
            }
            else if (notes.size() == 1)
            {
                item.midiNoteText =
                    juce::MidiMessage::getMidiNoteName(notes[0], true, true, 3) + " " + juce::String(notes[0]);
            }
            else
            {
                item.midiNoteText = juce::MidiMessage::getMidiNoteName(notes[0], true, true, 3) + " +"
                                    + juce::String(static_cast<int>(notes.size()) - 1);
            }
        }

        gridItems.push_back(std::move(item));
    }

    minimalGrid->setItems(std::move(gridItems));
    minimalGrid->setSelectedIndex(selectedLogicalIndex);
}

void Editor::rebuildZoneButtons()
{
    for (auto &btn : zoneButtons)
        removeChildComponent(btn.get());

    zoneButtons.clear();

    if (logicalInstruments.empty() || selectedLogicalIndex < 0
        || selectedLogicalIndex >= static_cast<int>(logicalInstruments.size()))
        return;

    const auto &inst = logicalInstruments[selectedLogicalIndex];
    for (size_t i = 0; i < inst.zones.size(); ++i)
    {
        const bool active = (static_cast<int>(i) == inst.selectedZoneIndex);
        auto btn = std::make_unique<ZoneButton>(inst.zones[i].zoneName, active);
        const int zoneIdx = static_cast<int>(i);

        btn->onClick = [this, zoneIdx] { selectZone(selectedLogicalIndex, zoneIdx, true); };

        btn->setTheme(theme);
        if (currentView == EditorView::kitView)
            addAndMakeVisible(*btn);
        else
            addChildComponent(*btn);
        zoneButtons.push_back(std::move(btn));
    }

    resized();
}

int Editor::getActiveSamplerIndex() const
{
    if (logicalInstruments.empty() || selectedLogicalIndex < 0
        || selectedLogicalIndex >= static_cast<int>(logicalInstruments.size()))
        return -1;

    const auto &inst = logicalInstruments[selectedLogicalIndex];
    if (inst.zones.empty() || inst.selectedZoneIndex < 0
        || inst.selectedZoneIndex >= static_cast<int>(inst.zones.size()))
        return -1;

    return inst.zones[inst.selectedZoneIndex].samplerIndex;
}

void Editor::selectLogicalInstrument(int index)
{
    if (logicalInstruments.empty())
        return;

    selectedLogicalIndex = juce::jlimit(0, static_cast<int>(logicalInstruments.size()) - 1, index);
    instSelectorButton.setInstrumentName(logicalInstruments[selectedLogicalIndex].name);
    outBusButton.setBusIndex(logicalInstruments[selectedLogicalIndex].outputBus);

    rebuildZoneButtons();
    selectZone(selectedLogicalIndex, logicalInstruments[selectedLogicalIndex].selectedZoneIndex, false);
}

void Editor::selectZone(int logicalIndex, int zoneIndex, bool triggerPreview)
{
    if (logicalInstruments.empty())
        return;

    selectedLogicalIndex = juce::jlimit(0, static_cast<int>(logicalInstruments.size()) - 1, logicalIndex);
    auto &inst = logicalInstruments[selectedLogicalIndex];

    if (!inst.zones.empty())
        inst.selectedZoneIndex = juce::jlimit(0, static_cast<int>(inst.zones.size()) - 1, zoneIndex);
    else
        inst.selectedZoneIndex = 0;

    for (size_t i = 0; i < zoneButtons.size(); ++i)
        zoneButtons[i]->setActive(static_cast<int>(i) == inst.selectedZoneIndex);

    bindInstrumentKnobs();
    updateInstrumentDisplay();

    const int samplerIdx = getActiveSamplerIndex();
    if (triggerPreview && samplerIdx >= 0)
    {
        const auto note = processor.getMidiMap().noteForInstrument(samplerIdx);
        const int midiNote = (note >= 0) ? note : 36;
        processor.getSampler().noteOn(samplerIdx, midiNote, 1.0f, processor.getSampler().currentSamplePosition());
        if (!theme.minimalStyle)
        {
            scope.hitReceived(inst.name, inst.piece, midiNote, 1.0f);

            if (!kitView.triggerHitForSamplerIndex(samplerIdx, 1.0f))
            {
                if (inst.piece != KitPiece::count)
                    kitView.triggerHitForPiece(inst.piece, 1.0f);
            }
        }
        else if (minimalGrid != nullptr)
        {
            minimalGrid->triggerItemHit(selectedLogicalIndex, 1.0f);
        }
    }

    if (minimalGrid != nullptr)
        minimalGrid->setSelectedIndex(selectedLogicalIndex);

    repaint();
}

void Editor::selectInstrument(int samplerIndex)
{
    for (size_t l = 0; l < logicalInstruments.size(); ++l)
    {
        for (size_t z = 0; z < logicalInstruments[l].zones.size(); ++z)
        {
            if (logicalInstruments[l].zones[z].samplerIndex == samplerIndex)
            {
                selectLogicalInstrument(static_cast<int>(l));
                selectZone(static_cast<int>(l), static_cast<int>(z), false);
                return;
            }
        }
    }
}

void Editor::bindInstrumentKnobs()
{
    const int samplerIdx = getActiveSamplerIndex();
    if (samplerIdx < 0)
        return;

    const auto prefix = "inst" + juce::String(samplerIdx) + ".";

    if (auto *p = processor.findParameter(prefix + "level"))
        instVolumeKnob->attachToParameter(p);

    if (auto *p = processor.findParameter(prefix + "pan"))
        instPanKnob->attachToParameter(p);

    if (auto *p = processor.findParameter(prefix + "pitch"))
        instPitchKnob->attachToParameter(p);

    if (auto *p = processor.findParameter(prefix + "dynamics"))
        instDynamicsKnob->attachToParameter(p);
}

void Editor::updateInstrumentDisplay()
{
    if (logicalInstruments.empty() || selectedLogicalIndex < 0
        || selectedLogicalIndex >= static_cast<int>(logicalInstruments.size()))
        return;

    const auto &inst = logicalInstruments[selectedLogicalIndex];
    instSelectorButton.setInstrumentName(inst.name);
    outBusButton.setBusIndex(inst.outputBus);

    const int samplerIdx = getActiveSamplerIndex();
    if (samplerIdx >= 0)
    {
        const auto params = processor.getSampler().getInstrumentParams(samplerIdx);
        instCurveButton.setCurve(params.velocityCurve);
        instCurvePreview.setCurve(params.velocityCurve);
    }

    const bool isLearningThis = (learningInstrument >= 0 && learningInstrument == samplerIdx);
    instLearnButton.setLearning(isLearningThis && !learningAddMode);
    instAddNoteButton.setLearning(isLearningThis && learningAddMode);
    rebuildNoteChips();
    syncMinimalGridItems();
}

void Editor::rebuildNoteChips()
{
    const int samplerIdx = getActiveSamplerIndex();
    const auto notes = (samplerIdx >= 0) ? processor.getMidiMap().notesForInstrument(samplerIdx) : std::vector<int> {};

    bool same = (notes.size() == noteChipButtons.size());
    if (same)
    {
        for (size_t i = 0; i < notes.size(); ++i)
        {
            if (noteChipButtons[i]->getMidiNote() != notes[i])
            {
                same = false;
                break;
            }
        }
    }
    if (same)
        return;

    for (auto &chip : noteChipButtons)
        removeChildComponent(chip.get());
    noteChipButtons.clear();

    const bool isKit = (currentView == EditorView::kitView);
    for (int n : notes)
    {
        const auto name = juce::MidiMessage::getMidiNoteName(n, true, true, 3);
        auto chip = std::make_unique<NoteChipButton>(n, name);
        chip->setTheme(theme);
        chip->onClick = [this, n] { removeNoteAssignment(n); };
        if (isKit)
            addAndMakeVisible(*chip);
        else
            addChildComponent(*chip);
        noteChipButtons.push_back(std::move(chip));
    }

    resized();
    repaint();
}

void Editor::removeNoteAssignment(int midiNote)
{
    if (midiNote < 0)
        return;

    if (processor.getMidiMap().removeNote(midiNote))
    {
        processor.saveCustomMapPreset("Custom");
        statusText =
            "Removed note " + juce::MidiMessage::getMidiNoteName(midiNote, true, true, 3) + " (saved to Custom)";
        updateInstrumentDisplay();
        repaint();
    }
}

void Editor::armLearn(int samplerIndex, bool addExtra)
{
    if (samplerIndex < 0)
        return;

    auto &map = processor.getMidiMap();
    if (learningInstrument == samplerIndex && learningAddMode == addExtra)
    {
        map.cancelLearn();
        learningInstrument = -1;
        learningAddMode = false;
        statusText = "MIDI learn cancelled";
    }
    else
    {
        learningInstrument = samplerIndex;
        learningAddMode = addExtra;
        const std::string prefix = addExtra ? "addnote" : "note";
        map.beginLearn(prefix + std::to_string(samplerIndex), true);
        statusText = addExtra ? "Add MIDI note armed - hit an extra pad" : "MIDI learn armed - hit your drum pad";
    }

    updateInstrumentDisplay();
    repaint();
}

juce::String Editor::noteLabelFor(int samplerIndex) const
{
    if (samplerIndex < 0)
        return "--";

    const auto notes = processor.getMidiMap().notesForInstrument(samplerIndex);
    if (notes.empty())
        return "--";

    juce::StringArray names;
    for (int n : notes)
        names.add(juce::MidiMessage::getMidiNoteName(n, true, true, 3));
    return names.joinIntoString(", ");
}

void Editor::kitChanged()
{
    kitErrorText = processor.getLastKitError();

    juce::String title = processor.getSampler().kitTitleString();
    if (title.isEmpty())
    {
        const auto p = processor.getCurrentKitPath();
        if (p.isNotEmpty())
            title = juce::File(p).getParentDirectory().getFileName();
        else
            title = "GLORP DEMO KIT";
    }
    kitSelectorButton.setKitName(title);

    buildLogicalInstruments();

    std::vector<juce::String> names;
    for (int i = 0; i < processor.getSampler().numInstruments(); ++i)
        names.push_back(processor.getSampler().instrumentName(i));

    kitView.setInstrumentNames(names);
    kitView.applyKitVisuals(processor.getCurrentKit());

    if (!logicalInstruments.empty())
    {
        selectedLogicalIndex = juce::jlimit(0, static_cast<int>(logicalInstruments.size()) - 1, selectedLogicalIndex);
        selectZone(selectedLogicalIndex, 0, false);
    }

    statusText = processor.getSampler().isKitLoaded()
                     ? juce::String(processor.getSampler().numInstruments()) + " instruments, "
                           + juce::String(processor.getSampler().usedBusCount()) + " output buses"
                     : "Glorp Demo Kit ready";

    if (mixerView != nullptr)
        mixerView->refreshChannels();

    repaint();
}

void Editor::parametersChanged()
{
    updateInstrumentDisplay();
    bindInstrumentKnobs();
    repaint();
}

//==============================================================================
void Editor::timerCallback()
{
    if (!windowIconApplied)
    {
        if (auto *top = getTopLevelComponent())
        {
            if (auto *peer = top->getPeer())
            {
                auto icon = juce::ImageFileFormat::loadFrom(GlorpAssets::glorpdrums_icon_png,
                                                            (size_t) GlorpAssets::glorpdrums_icon_pngSize);
                if (icon.isValid())
                {
                    if (auto *dw = dynamic_cast<juce::DocumentWindow *>(top))
                        dw->setIcon(icon);
                    peer->setIcon(icon);
                    windowIconApplied = true;
                }
            }
        }
    }

    auto &sampler = processor.getSampler();
    HitEvent event;

    while (sampler.popHit(event))
    {
        if (theme.minimalStyle)
        {
            if (minimalGrid != nullptr)
            {
                for (size_t l = 0; l < logicalInstruments.size(); ++l)
                {
                    bool matched = false;
                    for (const auto &z : logicalInstruments[l].zones)
                    {
                        if (z.samplerIndex == event.instrumentIndex)
                        {
                            minimalGrid->triggerItemHit(static_cast<int>(l), event.velocity);
                            matched = true;
                            break;
                        }
                    }
                    if (matched)
                        break;
                }
            }
        }
        else
        {
            if (!kitView.triggerHitForSamplerIndex(event.instrumentIndex, event.velocity))
            {
                const auto instName = processor.getSampler().instrumentName(event.instrumentIndex);
                kitView.triggerHit(instName, event.velocity);
            }

            const auto instName = processor.getSampler().instrumentName(event.instrumentIndex);
            const auto piece = DrumKitView::pieceForName(instName);
            scope.hitReceived(instName, piece, event.note, event.velocity);
        }
    }

    if (theme.minimalStyle)
    {
        if (minimalGrid != nullptr)
            minimalGrid->tickAnimations();

        const float pkL = std::clamp(sampler.getMasterPeakL(), 0.0f, 1.0f);
        const float pkR = std::clamp(sampler.getMasterPeakR(), 0.0f, 1.0f);
        const float nextL = (pkL > minimalMasterLevelL) ? pkL : minimalMasterLevelL * 0.85f;
        const float nextR = (pkR > minimalMasterLevelR) ? pkR : minimalMasterLevelR * 0.85f;
        const bool meterChanged =
            (std::abs(nextL - minimalMasterLevelL) > 0.004f || std::abs(nextR - minimalMasterLevelR) > 0.004f);
        minimalMasterLevelL = (nextL < 0.004f) ? 0.0f : nextL;
        minimalMasterLevelR = (nextR < 0.004f) ? 0.0f : nextR;
        if (meterChanged && currentView == EditorView::kitView && !minimalMasterCardRect.isEmpty())
            repaint(minimalMasterCardRect.toNearestInt().expanded(2));
    }
    else
    {
        const float cc4 = processor.getHiHatCC4();
        static float lastReportedCC4 = -1.0f;
        if (std::abs(cc4 - lastReportedCC4) > 0.005f)
        {
            lastReportedCC4 = cc4;
            scope.controllerReceived(4, static_cast<int>(cc4 * 127.0f));
        }
    }

    processor.drainControlQueue();

    const auto isLearning = processor.getMidiMap().isLearning();

    if (wasLearning && !isLearning)
    {
        if (learningInstrument >= 0)
        {
            const bool wasAdd = learningAddMode;
            learningInstrument = -1;
            learningAddMode = false;
            processor.saveCustomMapPreset("Custom");
            statusText = wasAdd ? "Extra MIDI note added (saved to Custom)" : "MIDI learned (saved to Custom)";
        }
        updateInstrumentDisplay();
        repaint();
    }

    wasLearning = isLearning;

    static int debugFlushTick = 0;
    if (++debugFlushTick >= 15)
    {
        debugFlushTick = 0;
        if (DebugLog::instance().hasPendingEntries())
            DebugLog::instance().flushToFile();
    }
}

//==============================================================================
void Editor::resized()
{
    const auto b = getLocalBounds();
    const int w = b.getWidth();
    const int h = b.getHeight();

    if (theme.minimalStyle)
    {
        const float hdrScale = juce::jlimit(1.0f, 1.24f, glorp::getUiTextScale());
        const int menuY = 12;
        const int menuH = juce::roundToInt(30.0f * juce::jlimit(1.0f, 1.14f, hdrScale));
        const int tabW = juce::roundToInt(74.0f * hdrScale);
        const int fileW = juce::roundToInt(50.0f * hdrScale);
        const int presetsW = juce::roundToInt(74.0f * hdrScale);
        const int midiW = juce::roundToInt(48.0f * hdrScale);
        const int settingsW = juce::roundToInt(78.0f * hdrScale);
        const int themeW = menuH;
        const int gap = 6;

        // Right group: Utility menus + Dark/Light toggle
        int rightX = w - 20 - themeW;
        minimalThemeToggleButton.setBounds(rightX, menuY, themeW, menuH);
        rightX -= gap + settingsW;
        settingsButton.setBounds(rightX, menuY, settingsW, menuH);
        rightX -= gap + midiW;
        midiButton.setBounds(rightX, menuY, midiW, menuH);
        rightX -= gap + presetsW;
        presetsButton.setBounds(rightX, menuY, presetsW, menuH);
        rightX -= gap + fileW;
        fileButton.setBounds(rightX, menuY, fileW, menuH);

        // Center-left segmented view tabs: HOME | MIXER | PRACTICE
        const int tabsTotalW = tabW * 3 + 8;
        const int tabStartX = std::max(222, std::min(rightX - 18 - tabsTotalW, (w - tabsTotalW) / 2 - 30));
        homeTabButton.setBounds(tabStartX, menuY, tabW, menuH);
        viewToggleButton.setBounds(tabStartX + tabW + 4, menuY, tabW, menuH);
        practiceToggleButton.setBounds(tabStartX + (tabW + 4) * 2, menuY, tabW + 8, menuH);

        // Left Column: Controls Card + Master Card
        const int panelX = 20;
        const int panelY = 66;
        const int panelW = 248;
        const int innerPad = 12;
        const int innerW = panelW - innerPad * 2;

        instSelectorButton.setBounds(panelX + innerPad, panelY + 26, innerW, 28);
        outBusButton.setBounds(panelX + innerPad, panelY + 58, innerW, 22);

        const int zoneBoxY = panelY + 88;
        const int zoneInnerPad = 8;
        const int zoneHeaderH = 18;
        const int zoneButtonsY = zoneBoxY + zoneHeaderH + 4;
        const int nZones = static_cast<int>(zoneButtons.size());
        const int zCols = (nZones > 6) ? 3 : ((nZones <= 1) ? 1 : 2);
        const int zGap = 4;
        const int zBtnW = (innerW - zoneInnerPad * 2 - zGap * (zCols - 1)) / zCols;
        const int zBtnH = (nZones > 6) ? 20 : 22;

        int currentZoneBottom = zoneButtonsY + zBtnH;
        if (!zoneButtons.empty())
        {
            currentZoneBottom = zoneButtonsY;
            for (size_t i = 0; i < zoneButtons.size(); ++i)
            {
                const int row = static_cast<int>(i) / zCols;
                const int col = static_cast<int>(i) % zCols;
                const int bx = panelX + innerPad + zoneInnerPad + col * (zBtnW + zGap);
                const int by = zoneButtonsY + row * (zBtnH + zGap);
                zoneButtons[i]->setBounds(bx, by, zBtnW, zBtnH);
                currentZoneBottom = std::max(currentZoneBottom, by + zBtnH);
            }
        }

        // Zone setting knobs directly below zone selector inside grouped zone box
        const int kW = 74;
        const int kH = 74;
        const int kCol1 = panelX + innerPad + zoneInnerPad + 10;
        const int kCol2 = panelX + panelW - innerPad - zoneInnerPad - 10 - kW;
        const int kRow1 = currentZoneBottom + 8;
        const int kRow2 = kRow1 + kH + 6;

        instVolumeKnob->setBounds(kCol1, kRow1, kW, kH);
        instPanKnob->setBounds(kCol2, kRow1, kW, kH);
        instPitchKnob->setBounds(kCol1, kRow2, kW, kH);
        instDynamicsKnob->setBounds(kCol2, kRow2, kW, kH);

        const int curveY = kRow2 + kH + 8;
        instCurveButton.setBounds(panelX + innerPad + zoneInnerPad, curveY, innerW - zoneInnerPad * 2, 22);

        const int previewY = curveY + 26;
        const int previewH = 54;
        instCurvePreview.setBounds(panelX + innerPad + zoneInnerPad, previewY, innerW - zoneInnerPad * 2, previewH);

        const int trayX = panelX + innerPad + zoneInnerPad;
        const int trayW = innerW - zoneInnerPad * 2;
        const int trayY = previewY + previewH + 8;
        const int chipCols = 3;
        const int chipGap = 4;
        const int chipH = 20;
        const int chipRows = std::max(1, static_cast<int>((noteChipButtons.size() + chipCols - 1) / chipCols));
        const int trayH = chipRows * chipH + (chipRows - 1) * chipGap + 6;
        notesTrayRect = {
            static_cast<float>(trayX), static_cast<float>(trayY), static_cast<float>(trayW), static_cast<float>(trayH)};

        const int chipW = (trayW - 6 - chipGap * (chipCols - 1)) / chipCols;
        for (size_t i = 0; i < noteChipButtons.size(); ++i)
        {
            const int r = static_cast<int>(i) / chipCols;
            const int c = static_cast<int>(i) % chipCols;
            noteChipButtons[i]->setBounds(
                trayX + 3 + c * (chipW + chipGap), trayY + 3 + r * (chipH + chipGap), chipW, chipH);
        }

        const int noteRowY = trayY + trayH + 6;
        const int learnH = 24;
        const int addW = 66;
        const int learnW = trayW - addW - 6;
        instLearnButton.setBounds(trayX, noteRowY, learnW, learnH);
        instAddNoteButton.setBounds(trayX + learnW + 6, noteRowY, addW, learnH);

        const int zoneBoxBottom = noteRowY + learnH + 10;
        minimalZoneGroupRect = {static_cast<float>(panelX + innerPad),
                                static_cast<float>(zoneBoxY),
                                static_cast<float>(innerW),
                                static_cast<float>(zoneBoxBottom - zoneBoxY)};

        const int controlsBottom = zoneBoxBottom + 10;
        minimalControlsCardRect = {static_cast<float>(panelX),
                                   static_cast<float>(panelY),
                                   static_cast<float>(panelW),
                                   static_cast<float>(controlsBottom - panelY)};
        leftPanelHeight = minimalControlsCardRect.getHeight();

        // Master card below Zone/Controls card
        const int masterTop = controlsBottom + 10;
        const int masterH = std::max(92, std::min(126, h - 14 - masterTop));
        minimalMasterCardRect = {static_cast<float>(panelX),
                                 static_cast<float>(masterTop),
                                 static_cast<float>(panelW),
                                 static_cast<float>(masterH)};

        if (masterVolumeKnob != nullptr)
        {
            const int mkSize = std::min(78, masterH - 12);
            masterVolumeKnob->setBounds(panelX + 12, masterTop + (masterH - mkSize) / 2 + 4, mkSize, mkSize - 4);
        }

        // Right Workspace: Active Kit dropdown + Instrument Grid
        const int gridX = panelX + panelW + 14;
        const int gridW = std::max(120, w - gridX - 20);
        kitSelectorButton.setBounds(gridX, panelY, gridW, 32);

        const int gridY = panelY + 40;
        const int gridH = std::max(100, h - 14 - gridY);
        if (minimalGrid != nullptr)
            minimalGrid->setBounds(gridX, gridY, gridW, gridH);

        if (mixerView != nullptr)
            mixerView->setBounds(16, 62, w - 32, h - 76);

        if (practiceView != nullptr)
            practiceView->setBounds(16, 62, w - 32, h - 76);

        if (edrumWizard != nullptr)
            edrumWizard->setBounds(getLocalBounds());
        return;
    }

    // Classic Sketch / Dark / Clean / High Contrast layout
    // 1. Header menu buttons placed in top right section
    const float hdrScale = juce::jlimit(1.0f, 1.24f, glorp::getUiTextScale());
    const int menuY = 16;
    const int menuH = juce::roundToInt(30.0f * juce::jlimit(1.0f, 1.14f, hdrScale));
    const int viewW = juce::roundToInt(104.0f * hdrScale);
    const int practiceW = juce::roundToInt(92.0f * hdrScale);
    const int fileW = juce::roundToInt(50.0f * hdrScale);
    const int presetsW = juce::roundToInt(80.0f * hdrScale);
    const int midiW = juce::roundToInt(50.0f * hdrScale);
    const int settingsW = juce::roundToInt(86.0f * hdrScale);
    const int gap = 8;

    const int totalMenuW = viewW + gap + practiceW + gap + fileW + gap + presetsW + gap + midiW + gap + settingsW;
    int curX = std::max(256, w - 24 - totalMenuW);
    viewToggleButton.setBounds(curX, menuY, viewW, menuH);
    curX += viewW + gap;
    practiceToggleButton.setBounds(curX, menuY, practiceW, menuH);
    curX += practiceW + gap;
    fileButton.setBounds(curX, menuY, fileW, menuH);
    curX += fileW + gap;
    presetsButton.setBounds(curX, menuY, presetsW, menuH);
    curX += presetsW + gap;
    midiButton.setBounds(curX, menuY, midiW, menuH);
    curX += midiW + gap;
    settingsButton.setBounds(curX, menuY, settingsW, menuH);

    // 2. Bottom strip
    const int bottomH = 135;
    const int bottomY = h - bottomH - 12;

    const bool isPractice = (currentView == EditorView::practiceView);

    if (isPractice)
    {
        // In practice mode, MIDI Activity scope spans across the full bottom strip
        scope.setBounds(24, bottomY, w - 48, bottomH);
    }
    else
    {
        // Master Volume in bottom right
        const int masterW = 110;
        const int masterX = w - masterW - 24;
        if (masterVolumeKnob != nullptr)
            masterVolumeKnob->setBounds(masterX, bottomY + 16, masterW, bottomH - 20);

        // MIDI Activity scope spanning bottom
        const int scopeX = 24;
        const int scopeW = masterX - scopeX - 18;
        scope.setBounds(scopeX, bottomY, scopeW, bottomH);
    }

    // 3. Left Panel ("INSTRUMENT SETTINGS")
    const int panelX = 24;
    const int panelY = 74;
    const int panelW = 196;

    // Inside Left Panel:
    // Selector button
    instSelectorButton.setBounds(panelX + 14, panelY + 52, panelW - 28, 28);

    // Output bus button
    outBusButton.setBounds(panelX + 14, panelY + 84, panelW - 28, 24);

    // Zone buttons layout (2 columns grid)
    const int zoneY = panelY + 114;
    const int zoneW = (panelW - 28 - 6) / 2;
    const int zoneH = 24;
    const int zoneGap = 4;

    int currentZoneBottom = zoneY;

    if (!zoneButtons.empty())
    {
        if (zoneButtons.size() == 1)
        {
            zoneButtons[0]->setBounds(panelX + 14, zoneY, panelW - 28, zoneH);
            currentZoneBottom = zoneY + zoneH;
        }
        else
        {
            for (size_t i = 0; i < zoneButtons.size(); ++i)
            {
                const int row = static_cast<int>(i / 2);
                const int col = static_cast<int>(i % 2);
                const int bx = panelX + 14 + col * (zoneW + 6);
                const int by = zoneY + row * (zoneH + zoneGap);
                zoneButtons[i]->setBounds(bx, by, zoneW, zoneH);
                currentZoneBottom = std::max(currentZoneBottom, by + zoneH);
            }
        }
    }
    else
    {
        currentZoneBottom = zoneY + zoneH;
    }

    // 4 Knobs (2x2 Grid)
    const int kSize = 68;
    const int kPadX = 16;
    const int kCol1 = panelX + kPadX;
    const int kCol2 = panelX + panelW - kPadX - kSize;
    const int kRow1 = currentZoneBottom + 10;
    const int kRow2 = kRow1 + kSize + 14;

    instVolumeKnob->setBounds(kCol1, kRow1, kSize, kSize + 14);
    instPanKnob->setBounds(kCol2, kRow1, kSize, kSize + 14);
    instPitchKnob->setBounds(kCol1, kRow2, kSize, kSize + 14);
    instDynamicsKnob->setBounds(kCol2, kRow2, kSize, kSize + 14);

    // Velocity Curve row: Preset button + DrumGizmo-style Curve Preview
    const int curveY = kRow2 + kSize + 12;
    const int curveH = 24;
    instCurveButton.setBounds(panelX + 14, curveY, panelW - 28, curveH);

    const int previewY = curveY + curveH + 6;
    const int previewH = 68;
    instCurvePreview.setBounds(panelX + 14, previewY, panelW - 28, previewH);

    // Assigned MIDI note chips tray + LEARN / + ADD buttons
    const int trayX = panelX + 14;
    const int trayW = panelW - 28;
    const int trayY = previewY + previewH + 8;
    const int chipCols = 3;
    const int chipGap = 4;
    const int chipH = 20;
    const int chipRows = std::max(1, static_cast<int>((noteChipButtons.size() + chipCols - 1) / chipCols));
    const int trayH = chipRows * chipH + (chipRows - 1) * chipGap + 6;
    notesTrayRect = {
        static_cast<float>(trayX), static_cast<float>(trayY), static_cast<float>(trayW), static_cast<float>(trayH)};

    const int chipW = (trayW - 6 - chipGap * (chipCols - 1)) / chipCols;
    for (size_t i = 0; i < noteChipButtons.size(); ++i)
    {
        const int r = static_cast<int>(i) / chipCols;
        const int c = static_cast<int>(i) % chipCols;
        noteChipButtons[i]->setBounds(
            trayX + 3 + c * (chipW + chipGap), trayY + 3 + r * (chipH + chipGap), chipW, chipH);
    }

    const int noteRowY = trayY + trayH + 5;
    const int learnH = 24;
    const int addW = 64;
    const int learnW = trayW - addW - 6;
    instLearnButton.setBounds(trayX, noteRowY, learnW, learnH);
    instAddNoteButton.setBounds(trayX + learnW + 6, noteRowY, addW, learnH);

    leftPanelHeight = static_cast<float>((noteRowY + learnH + 12) - panelY);

    // 4. Central drum kit view with kit dropdown placed above it
    const int kitX = panelX + panelW + 16;
    const int kitW = w - kitX - 20;

    const int kitDropW = std::min(340, kitW - 20);
    const int kitDropX = kitX + (kitW - kitDropW) / 2;
    kitSelectorButton.setBounds(kitDropX, 52, kitDropW, 28);

    const int kitY = 84;
    const int kitH = bottomY - kitY - 8;
    kitView.setBounds(kitX, kitY, kitW, kitH);

    if (mixerView != nullptr)
        mixerView->setBounds(16, 56, w - 32, h - 68);

    if (practiceView != nullptr)
        practiceView->setBounds(16, 56, w - 32, bottomY - 56 - 6);

    if (edrumWizard != nullptr)
        edrumWizard->setBounds(getLocalBounds());
}

//==============================================================================
void Editor::paint(juce::Graphics &g)
{
    const auto b = getLocalBounds().toFloat();

    if (theme.minimalStyle)
    {
        // Outer chassis background + hairline border
        g.fillAll(theme.background);
        g.setColour(theme.panelEdge);
        g.drawRoundedRectangle(b.reduced(1.0f), 6.0f, 1.0f);

        // Top chassis bar
        const auto headerRect = juce::Rectangle<float>(0.0f, 0.0f, b.getWidth(), 54.0f);
        g.setColour(theme.panel);
        g.fillRect(headerRect);
        g.setColour(theme.panelEdge);
        g.drawLine(0.0f, 54.0f, b.getWidth(), 54.0f, 1.0f);

        // Subtle technical micro-dots in top-left & top-right corners (Rift motif)
        g.setColour(theme.inkSoft.withAlpha(0.35f));
        g.fillEllipse(8.0f, 8.0f, 3.0f, 3.0f);
        g.fillEllipse(b.getWidth() - 11.0f, 8.0f, 3.0f, 3.0f);

        // Top-Left: Authentic GlorpDrums SVG Logo + Wordmark
        const auto logoTarget = juce::Rectangle<float>(16.0f, 5.0f, 54.0f, 44.0f);
        if (cachedLogoImage.isValid())
        {
            g.drawImage(cachedLogoImage, logoTarget);
        }
        else if (logo != nullptr)
        {
            logo->drawWithin(g, logoTarget, juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid, 1.0f);
        }

        g.setFont(displayFont(16.0f));
        g.setColour(theme.ink);
        g.drawFittedText(
            "GLORP DRUMS", juce::Rectangle<int>(76, 12, 140, 18), juce::Justification::centredLeft, 1, 0.78f);
        g.setFont(uiFont(9.5f).boldened());
        g.setColour(theme.inkSoft);
        g.drawFittedText(
            "MINIMAL STUDIO", juce::Rectangle<int>(76, 30, 140, 14), juce::Justification::centredLeft, 1, 0.82f);

        if (currentView == EditorView::kitView)
        {
            // Left Instrument & Zone Controls Card
            drawMinimalCard(g, minimalControlsCardRect, theme, 7.0f);

            g.setFont(uiFont(10.5f).boldened());
            g.setColour(theme.inkSoft);
            g.drawText("INSTRUMENT",
                       juce::Rectangle<float>(minimalControlsCardRect.getX() + 12.0f,
                                              minimalControlsCardRect.getY() + 7.0f,
                                              minimalControlsCardRect.getWidth() - 24.0f,
                                              16.0f),
                       juce::Justification::centredLeft,
                       false);

            // Grouped Zone Selector + Zone Setting Knobs Sub-Box
            g.setColour(theme.trough.withAlpha(theme.isDark ? 0.45f : 0.48f));
            g.fillRoundedRectangle(minimalZoneGroupRect, 5.0f);
            g.setColour(theme.panelEdge.withAlpha(0.7f));
            g.drawRoundedRectangle(minimalZoneGroupRect.reduced(0.5f), 5.0f, 1.0f);

            g.setFont(uiFont(10.0f).boldened());
            g.setColour(theme.inkSoft);
            g.drawText("ZONE & PARAMETERS",
                       juce::Rectangle<float>(minimalZoneGroupRect.getX() + 8.0f,
                                              minimalZoneGroupRect.getY() + 4.0f,
                                              minimalZoneGroupRect.getWidth() - 16.0f,
                                              16.0f),
                       juce::Justification::centredLeft,
                       false);

            // Assigned MIDI Notes tray inside grouped zone section
            if (instLearnButton.isVisible() && !notesTrayRect.isEmpty())
            {
                g.setColour(theme.trough);
                g.fillRoundedRectangle(notesTrayRect, 4.0f);
                g.setColour(theme.panelEdge.withAlpha(0.55f));
                g.drawRoundedRectangle(notesTrayRect.reduced(0.5f), 4.0f, 1.0f);

                if (noteChipButtons.empty())
                {
                    g.setFont(uiFont(10.0f).boldened());
                    g.setColour(theme.inkSoft);
                    g.drawText("NO NOTES ASSIGNED", notesTrayRect, juce::Justification::centred, false);
                }
            }

            // Master Output Card + Stereo Slanted Meters
            drawMinimalCard(g, minimalMasterCardRect, theme, 7.0f);
            const float meterX = (masterVolumeKnob != nullptr)
                                     ? static_cast<float>(masterVolumeKnob->getRight()) + 10.0f
                                     : minimalMasterCardRect.getX() + 92.0f;
            const float meterW = std::max(40.0f, minimalMasterCardRect.getRight() - 12.0f - meterX);
            const float meterTop = minimalMasterCardRect.getY() + 10.0f;

            g.setFont(uiFont(10.0f).boldened());
            g.setColour(theme.inkSoft);
            g.drawText("MASTER OUT",
                       juce::Rectangle<float>(meterX, meterTop, meterW, 14.0f),
                       juce::Justification::centredLeft,
                       false);

            const float barY1 = meterTop + 20.0f;
            const float barH = 16.0f;
            drawSlantedMeter(
                g, juce::Rectangle<float>(meterX, barY1, meterW, barH), theme, minimalMasterLevelL, theme.accent, 14);
            drawSlantedMeter(g,
                             juce::Rectangle<float>(meterX, barY1 + barH + 6.0f, meterW, barH),
                             theme,
                             minimalMasterLevelR,
                             theme.accentAlt,
                             14);
        }
        return;
    }

    // Classic Sketch / Dark / Clean / High Contrast rendering
    // 1. Paper background
    g.fillAll(theme.background);

    // 2. Outer window sketchy border
    drawSketchRect(g, b.reduced(3.0f), theme.panelEdge, 2.0f, 1);

    // 3. Top-left: Glorp Drummer Logo & Stacked "GLORP DRUMS" Title
    if (cachedLogoImage.isValid())
    {
        g.drawImage(cachedLogoImage, juce::Rectangle<float>(24.0f, 10.0f, 62.0f, 48.0f));
    }
    else if (logo != nullptr)
    {
        auto logoTarget = juce::Rectangle<float>(24.0f, 10.0f, 62.0f, 48.0f);
        logo->drawWithin(g, logoTarget, juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid, 1.0f);
    }

    g.setFont(displayFont(24.0f));
    g.setColour(theme.ink);
    g.drawFittedText("GLORP", juce::Rectangle<int>(92, 8, 160, 24), juce::Justification::centredLeft, 1, 0.72f);
    g.drawFittedText("DRUMS", juce::Rectangle<int>(92, 30, 160, 24), juce::Justification::centredLeft, 1, 0.72f);

    if (currentView == EditorView::kitView)
    {
        // 4. Left Panel Card ("INSTRUMENT SETTINGS")
        const auto panelRect = juce::Rectangle<float>(24.0f, 74.0f, 196.0f, leftPanelHeight);
        g.setColour(theme.panel);
        g.fillRoundedRectangle(panelRect, 6.0f);
        drawSketchRect(g, panelRect, theme.panelEdge, 1.8f, 3);

        // Title inside card
        g.setFont(displayFont(18.0f));
        g.setColour(theme.ink);
        g.drawFittedText("INSTRUMENT",
                         juce::Rectangle<int>(juce::roundToInt(panelRect.getX()) + 6,
                                              juce::roundToInt(panelRect.getY()) + 8,
                                              juce::roundToInt(panelRect.getWidth()) - 12,
                                              20),
                         juce::Justification::centred,
                         1,
                         0.72f);
        g.drawFittedText("SETTINGS",
                         juce::Rectangle<int>(juce::roundToInt(panelRect.getX()) + 6,
                                              juce::roundToInt(panelRect.getY()) + 28,
                                              juce::roundToInt(panelRect.getWidth()) - 12,
                                              20),
                         juce::Justification::centred,
                         1,
                         0.72f);

        // Assigned MIDI note chips tray in Left Panel
        if (instLearnButton.isVisible() && !notesTrayRect.isEmpty())
        {
            g.setColour(theme.trough.withAlpha(0.75f));
            g.fillRoundedRectangle(notesTrayRect, 3.0f);
            drawSketchRect(g, notesTrayRect, theme.panelEdge.withAlpha(0.55f), 1.0f, 5);

            if (noteChipButtons.empty())
            {
                g.setFont(uiFont(11.0f));
                g.setColour(theme.inkSoft);
                g.drawText("NO NOTES", notesTrayRect, juce::Justification::centred, false);
            }
        }

        // 5. "MASTER" title above Master Volume Knob
        if (masterVolumeKnob != nullptr)
        {
            const auto mx = static_cast<float>(masterVolumeKnob->getX());
            const auto my = static_cast<float>(masterVolumeKnob->getY());
            const auto mw = static_cast<float>(masterVolumeKnob->getWidth());

            g.setFont(displayFont(18.0f));
            g.setColour(theme.ink);
            g.drawText(
                "MASTER", juce::Rectangle<float>(mx, my - 20.0f, mw, 18.0f), juce::Justification::centred, false);
        }
    }
}

} // namespace glorp
