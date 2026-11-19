/*
    StudioWorkspaces.cpp - MicsWorkspace & ExportWorkspace implementations for GlorpKit Studio v3.0.
*/

#include "StudioWorkspaces.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace glorp
{

namespace
{
juce::String formatBytesShort(int64_t bytes)
{
    char buf[48];
    if (bytes >= 1024LL * 1024LL * 1024LL)
        std::snprintf(buf, sizeof(buf), "%.2f GB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    else if (bytes >= 1024LL * 1024LL)
        std::snprintf(buf, sizeof(buf), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    else if (bytes >= 1024LL)
        std::snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(bytes) / 1024.0);
    else
        std::snprintf(buf, sizeof(buf), "%lld B", static_cast<long long>(bytes));
    return buf;
}

juce::String formatBusLabel(int bus)
{
    if (bus <= 0)
        return "M 1/2";
    const int ch = bus * 2 + 1;
    return juce::String(ch) + "/" + juce::String(ch + 1);
}

juce::Colour parseHexSafe(const std::string &hex, juce::Colour fallback = juce::Colour(0xffff8200))
{
    if (hex.empty())
        return fallback;
    juce::String s = juce::String::fromUTF8(hex.c_str()).trim();
    if (s.startsWithChar('#'))
        s = s.substring(1);
    if (s.length() == 6)
        return juce::Colour(static_cast<juce::uint32>(0xff000000u | static_cast<juce::uint32>(s.getHexValue32())));
    if (s.length() == 8)
        return juce::Colour(static_cast<juce::uint32>(s.getHexValue32()));
    return fallback;
}

void drawFlatBtn(juce::Graphics &g,
                 juce::Rectangle<float> r,
                 const juce::String &label,
                 juce::Colour bg,
                 juce::Colour borderCol,
                 juce::Colour textCol,
                 float fontSize = 11.5f)
{
    g.setColour(bg);
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(borderCol);
    g.drawRoundedRectangle(r, 5.0f, 1.0f);
    g.setColour(textCol);
    g.setFont(displayFont(fontSize));
    g.drawText(label, r.reduced(5.0f, 0.0f), juce::Justification::centred, true);
}
} // namespace

//==============================================================================
// MicsWorkspace
//==============================================================================
MicsWorkspace::MicsWorkspace(GlorpKitProject &proj, const Theme &themeIn, Callbacks cb)
    : project(proj), theme(themeIn), callbacks(std::move(cb))
{
}

void MicsWorkspace::setTheme(const Theme &t)
{
    theme = t;
    repaint();
}

void MicsWorkspace::refresh()
{
    repaint();
}

void MicsWorkspace::resized()
{
    auto area = getLocalBounds().toFloat().reduced(12.0f, 10.0f);
    headerBounds = area.removeFromTop(50.0f);
    area.removeFromTop(8.0f);
    listViewportBounds = area;

    const float by = headerBounds.getY() + 10.0f;
    const float bh = 30.0f;
    float rx = headerBounds.getRight();
    btnAutoBuses = {rx - 150.0f, by, 150.0f, bh};
    rx = btnAutoBuses.getX() - 8.0f;
    btnAddCloseMic = {rx - 132.0f, by, 132.0f, bh};
    rx = btnAddCloseMic.getX() - 8.0f;
    btnAddSharedRoom = {rx - 122.0f, by, 122.0f, bh};
    rx = btnAddSharedRoom.getX() - 8.0f;
    btnAddSharedOh = {rx - 134.0f, by, 134.0f, bh};
}

void MicsWorkspace::paint(juce::Graphics &g)
{
    g.fillAll(theme.background);

    // Header
    g.setColour(theme.ink);
    g.setFont(displayFont(17.0f));
    g.drawText("MICROPHONE ARCHITECTURE & ROUTING",
               headerBounds.getX(),
               headerBounds.getY() + 2.0f,
               360.0f,
               22.0f,
               juce::Justification::centredLeft,
               false);
    g.setColour(theme.inkSoft);
    g.setFont(uiFont(12.0f));
    g.drawText("Define shared kit-wide mics (Overheads, Rooms) and instrument-specific close mics (Snare Top/Btm, Kick "
               "In/Out)",
               headerBounds.getX(),
               headerBounds.getY() + 26.0f,
               std::max(180.0f, btnAddSharedOh.getX() - headerBounds.getX() - 12.0f),
               18.0f,
               juce::Justification::centredLeft,
               true);

    drawFlatBtn(g, btnAddSharedOh, "+ Shared Stereo OH", theme.trough, theme.panelEdge, theme.ink, 11.0f);
    drawFlatBtn(g, btnAddSharedRoom, "+ Shared Room", theme.trough, theme.panelEdge, theme.ink, 11.0f);
    drawFlatBtn(g, btnAddCloseMic, "+ Piece Close Mic", theme.accent, theme.accent, juce::Colours::white, 11.0f);
    drawFlatBtn(g, btnAutoBuses, "Auto-Assign Buses", theme.trough, theme.panelEdge, theme.ink, 11.0f);

    // Outer container
    g.setColour(theme.panel);
    g.fillRoundedRectangle(listViewportBounds, 8.0f);
    g.setColour(theme.panelEdge.withAlpha(0.7f));
    g.drawRoundedRectangle(listViewportBounds, 8.0f, 1.0f);

    // Build grouped sections: Shared Mics first, then per-piece close mics
    const auto sharedIndices = project.getSharedMicIndices();

    struct PieceMicGroup
    {
        std::string pieceName;
        std::string pieceId;
        std::vector<int> micIndices;
    };
    std::vector<PieceMicGroup> localGroups;
    std::set<int> accounted;
    for (int idx : sharedIndices)
        accounted.insert(idx);

    for (const auto &p : project.pieces)
    {
        auto locals = project.getPieceLocalMicIndices(p.id);
        if (!locals.empty())
        {
            for (int idx : locals)
                accounted.insert(idx);
            localGroups.push_back({p.name, p.id, std::move(locals)});
        }
    }
    // Any orphaned piece-scoped mics
    std::vector<int> orphans;
    for (size_t i = 0; i < project.mics.size(); ++i)
        if (accounted.count(static_cast<int>(i)) == 0)
            orphans.push_back(static_cast<int>(i));
    if (!orphans.empty())
        localGroups.push_back({"Unassigned Close Mics", "", std::move(orphans)});

    const float rowH = 44.0f;
    const float secHdrH = 28.0f;
    totalContentH = secHdrH + std::max(1, static_cast<int>(sharedIndices.size())) * rowH + 14.0f;
    for (const auto &grp : localGroups)
        totalContentH += secHdrH + static_cast<float>(grp.micIndices.size()) * rowH + 12.0f;
    if (localGroups.empty())
        totalContentH += secHdrH + 34.0f;

    auto inner = listViewportBounds.reduced(12.0f, 10.0f);
    scrollY = juce::jlimit(0.0f, std::max(0.0f, totalContentH - inner.getHeight()), scrollY);

    micCardHits.clear();
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(inner.toNearestInt());

        float y = inner.getY() - scrollY;
        const float w = inner.getWidth() - (totalContentH > inner.getHeight() ? 12.0f : 0.0f);

        auto drawSectionHeader = [&](const juce::String &title, juce::Colour dotCol, const juce::String &subtitle)
        {
            juce::Rectangle<float> hr {inner.getX(), y, w, secHdrH};
            if (hr.getBottom() >= inner.getY() && hr.getY() <= inner.getBottom())
            {
                g.setColour(dotCol);
                g.fillEllipse(hr.getX() + 2.0f, hr.getCentreY() - 4.0f, 8.0f, 8.0f);
                g.setColour(theme.ink);
                g.setFont(displayFont(12.5f));
                g.drawText(title, hr.withTrimmedLeft(16.0f).withWidth(280.0f), juce::Justification::centredLeft, false);
                g.setColour(theme.inkSoft);
                g.setFont(uiFont(11.0f));
                g.drawText(subtitle, hr.withTrimmedLeft(300.0f), juce::Justification::centredRight, true);
            }
            y += secHdrH;
        };

        auto drawMicRow = [&](int micIdx)
        {
            const auto &m = project.mics[static_cast<size_t>(micIdx)];
            juce::Rectangle<float> r {inner.getX(), y, w, rowH - 6.0f};
            if (r.getBottom() >= inner.getY() && r.getY() <= inner.getBottom())
            {
                g.setColour(theme.trough);
                g.fillRoundedRectangle(r, 6.0f);
                g.setColour(theme.panelEdge.withAlpha(0.7f));
                g.drawRoundedRectangle(r, 6.0f, 1.0f);

                // Layout from right to left so everything fits cleanly with zero overlap
                float rx = r.getRight() - 8.0f;
                const float cy = r.getY() + 7.0f;
                const float ch = r.getHeight() - 14.0f;

                juce::Rectangle<float> delR;
                if (project.mics.size() > 1)
                {
                    delR = {rx - 24.0f, cy, 24.0f, ch};
                    rx = delR.getX() - 6.0f;
                    drawFlatBtn(
                        g, delR, "x", theme.panel, theme.panelEdge.withAlpha(0.7f), juce::Colour(0xffef4444), 11.0f);
                }

                juce::Rectangle<float> busR {rx - 64.0f, cy, 64.0f, ch};
                rx = busR.getX() - 6.0f;
                drawFlatBtn(
                    g, busR, formatBusLabel(m.defaultOutputBus), theme.panel, theme.panelEdge, theme.ink, 10.5f);

                juce::Rectangle<float> phaseR {rx - 30.0f, cy, 30.0f, ch};
                rx = phaseR.getX() - 8.0f;
                drawFlatBtn(g,
                            phaseR,
                            juce::String::fromUTF8("\xc3\x98"),
                            m.defaultPhaseInvert ? theme.accent : theme.panel,
                            m.defaultPhaseInvert ? theme.accent : theme.panelEdge,
                            m.defaultPhaseInvert ? juce::Colours::white : theme.inkSoft,
                            11.5f);

                // Pan slider bar
                juce::Rectangle<float> panR {rx - 86.0f, cy, 86.0f, ch};
                rx = panR.getX() - 8.0f;
                g.setColour(theme.panel);
                g.fillRoundedRectangle(panR, 4.0f);
                g.setColour(theme.panelEdge.withAlpha(0.7f));
                g.drawRoundedRectangle(panR, 4.0f, 1.0f);
                const float panMid = panR.getCentreX();
                const float panFillX = panMid + std::clamp(m.defaultPan, -1.0f, 1.0f) * (panR.getWidth() * 0.44f);
                g.setColour(theme.accent.withAlpha(0.55f));
                g.fillRect(std::min(panMid, panFillX),
                           panR.getY() + 3.0f,
                           std::abs(panFillX - panMid),
                           panR.getHeight() - 6.0f);
                g.setColour(theme.ink);
                g.setFont(uiFont(10.0f));
                juce::String panLbl = "C";
                if (m.defaultPan < -0.02f)
                    panLbl = "L" + juce::String(static_cast<int>(std::round(-m.defaultPan * 100.0f)));
                else if (m.defaultPan > 0.02f)
                    panLbl = "R" + juce::String(static_cast<int>(std::round(m.defaultPan * 100.0f)));
                g.drawText("PAN " + panLbl, panR, juce::Justification::centred, false);

                // Level slider bar
                juce::Rectangle<float> lvlR {rx - 104.0f, cy, 104.0f, ch};
                rx = lvlR.getX() - 8.0f;
                g.setColour(theme.panel);
                g.fillRoundedRectangle(lvlR, 4.0f);
                g.setColour(theme.panelEdge.withAlpha(0.7f));
                g.drawRoundedRectangle(lvlR, 4.0f, 1.0f);
                const float normLvl = std::clamp(m.defaultLevel / 1.5f, 0.0f, 1.0f);
                g.setColour(theme.accent.withAlpha(0.45f));
                g.fillRoundedRectangle(lvlR.getX() + 1.0f,
                                       lvlR.getY() + 1.0f,
                                       (lvlR.getWidth() - 2.0f) * normLvl,
                                       lvlR.getHeight() - 2.0f,
                                       3.0f);
                g.setColour(theme.ink);
                g.setFont(uiFont(10.0f));
                const float db = (m.defaultLevel > 0.0001f) ? (20.0f * std::log10(m.defaultLevel)) : -60.0f;
                char dbbuf[24];
                std::snprintf(dbbuf, sizeof(dbbuf), "LVL %+.1f dB", db);
                g.drawText(dbbuf, lvlR, juce::Justification::centred, false);

                // Scope button
                juce::Rectangle<float> scopeR {rx - 108.0f, cy, 108.0f, ch};
                rx = scopeR.getX() - 6.0f;
                const bool isShared = (m.scope != "piece" || m.ownerPieceId.empty());
                const juce::Colour scCol = isShared ? juce::Colour(0xff2ecc71) : juce::Colour(0xfff59e0b);
                drawFlatBtn(g,
                            scopeR,
                            isShared ? "SHARED v" : (juce::String(m.ownerPieceId).toUpperCase() + " v"),
                            scCol.withAlpha(0.18f),
                            scCol.withAlpha(0.75f),
                            theme.ink,
                            10.0f);

                // Mono/Stereo pill
                juce::Rectangle<float> stR {rx - 62.0f, cy, 62.0f, ch};
                rx = stR.getX() - 8.0f;
                drawFlatBtn(g,
                            stR,
                            m.stereo ? "STEREO" : "MONO",
                            m.stereo ? theme.accent.withAlpha(0.24f) : theme.panel,
                            m.stereo ? theme.accent : theme.panelEdge,
                            theme.ink,
                            10.0f);

                // Mic Name + ID + Sample count on left
                juce::Rectangle<float> nameR {
                    r.getX() + 10.0f, r.getY() + 2.0f, std::max(80.0f, rx - (r.getX() + 14.0f)), r.getHeight() - 4.0f};
                g.setColour(theme.ink);
                g.setFont(displayFont(13.0f));
                const juce::String displayTitle = m.title.empty() ? juce::String(m.name) : juce::String(m.title);
                g.drawText(displayTitle, nameR.withHeight(18.0f), juce::Justification::centredLeft, true);

                const int sampleCnt = project.countSamplesUsingMic(m.name);
                g.setColour(theme.inkSoft);
                g.setFont(uiFont(10.5f));
                g.drawText("id: " + juce::String(m.name) + juce::String::fromUTF8("  \xc2\xb7  ")
                               + juce::String(sampleCnt) + " sample(s)",
                           nameR.withTrimmedTop(17.0f),
                           juce::Justification::centredLeft,
                           true);

                micCardHits.push_back({micIdx, r, nameR, stR, scopeR, lvlR, panR, phaseR, busR, delR});
            }
            y += rowH;
        };

        // 1. Shared / Kit-Wide Mics
        drawSectionHeader("SHARED / KIT-WIDE MICS (" + juce::String(sharedIndices.size()) + ")",
                          juce::Colour(0xff2ecc71),
                          "Available as drop lanes on every instrument & zone");
        if (sharedIndices.empty())
        {
            g.setColour(theme.inkSoft);
            g.setFont(uiFont(12.0f));
            g.drawText("No shared mics defined yet - add Overheads or Room mics above.",
                       inner.getX() + 16.0f,
                       y,
                       w - 20.0f,
                       26.0f,
                       juce::Justification::centredLeft,
                       false);
            y += rowH;
        }
        else
        {
            for (int idx : sharedIndices)
                drawMicRow(idx);
        }
        y += 14.0f;

        // 2. Instrument-Specific Close Mics
        if (localGroups.empty())
        {
            drawSectionHeader("INSTRUMENT-SPECIFIC CLOSE MICS (0)",
                              juce::Colour(0xfff59e0b),
                              "Only shown when editing their owning instrument");
            g.setColour(theme.inkSoft);
            g.setFont(uiFont(12.0f));
            g.drawText(
                "Add piece-specific mics like Snare Top, Snare Bottom, Kick In, or Kick Out to keep every zone clean.",
                inner.getX() + 16.0f,
                y,
                w - 20.0f,
                26.0f,
                juce::Justification::centredLeft,
                false);
        }
        else
        {
            for (const auto &grp : localGroups)
            {
                drawSectionHeader("CLOSE MICS - " + juce::String(grp.pieceName).toUpperCase() + " ("
                                      + juce::String(grp.micIndices.size()) + ")",
                                  juce::Colour(0xfff59e0b),
                                  "Scoped to " + juce::String(grp.pieceName));
                for (int idx : grp.micIndices)
                    drawMicRow(idx);
                y += 12.0f;
            }
        }
    }

    // Scrollbar
    if (totalContentH > inner.getHeight())
    {
        const float sbW = 6.0f;
        juce::Rectangle<float> track {inner.getRight() - sbW, inner.getY(), sbW, inner.getHeight()};
        g.setColour(theme.trough);
        g.fillRoundedRectangle(track, 3.0f);
        const float visFrac = inner.getHeight() / totalContentH;
        const float thumbH = std::max(24.0f, track.getHeight() * visFrac);
        const float maxS = std::max(1.0f, totalContentH - inner.getHeight());
        const float thumbY = track.getY() + (scrollY / maxS) * (track.getHeight() - thumbH);
        g.setColour(theme.panelEdge);
        g.fillRoundedRectangle(track.getX(), thumbY, sbW, thumbH, 3.0f);
    }
}

void MicsWorkspace::mouseDown(const juce::MouseEvent &e)
{
    const auto pt = e.position;

    if (btnAddSharedOh.contains(pt))
    {
        if (callbacks.onBeforeMutate)
            callbacks.onBeforeMutate("Add Shared Overhead Mic");
        project.findOrCreateMic("oh", "Overheads", "shared", "", true);
        if (callbacks.onMicsChanged)
            callbacks.onMicsChanged();
        if (callbacks.onToast)
            callbacks.onToast("Added Shared Stereo Overheads mic");
        repaint();
        return;
    }

    if (btnAddSharedRoom.contains(pt))
    {
        if (callbacks.onBeforeMutate)
            callbacks.onBeforeMutate("Add Shared Room Mic");
        std::string id = "room";
        std::string title = "Room Stereo";
        if (project.findMicIndex(id) >= 0)
        {
            id = "room-far";
            title = "Room Far Stereo";
        }
        project.findOrCreateMic(id, title, "shared", "", true);
        if (callbacks.onMicsChanged)
            callbacks.onMicsChanged();
        if (callbacks.onToast)
            callbacks.onToast("Added " + juce::String(title));
        repaint();
        return;
    }

    if (btnAddCloseMic.contains(pt))
    {
        promptAddCustomMic(true);
        return;
    }

    if (btnAutoBuses.contains(pt))
    {
        if (callbacks.onBeforeMutate)
            callbacks.onBeforeMutate("Auto-Assign DAW Buses");
        project.autoAssignDawBusesByGroup();
        if (callbacks.onMicsChanged)
            callbacks.onMicsChanged();
        if (callbacks.onToast)
            callbacks.onToast("Auto-assigned DAW output buses by mic group");
        repaint();
        return;
    }

    for (const auto &hit : micCardHits)
    {
        if (hit.micIndex < 0 || hit.micIndex >= static_cast<int>(project.mics.size()))
            continue;
        auto &m = project.mics[static_cast<size_t>(hit.micIndex)];

        if (!hit.delBounds.isEmpty() && hit.delBounds.contains(pt))
        {
            if (callbacks.onBeforeMutate)
                callbacks.onBeforeMutate("Delete Mic");
            std::string err;
            if (project.deleteMic(hit.micIndex, err))
            {
                if (callbacks.onMicsChanged)
                    callbacks.onMicsChanged();
                if (callbacks.onToast)
                    callbacks.onToast("Deleted mic channel");
            }
            repaint();
            return;
        }
        if (hit.stereoBounds.contains(pt))
        {
            if (callbacks.onBeforeMutate)
                callbacks.onBeforeMutate("Toggle Mic Stereo/Mono");
            m.stereo = !m.stereo;
            if (callbacks.onMicsChanged)
                callbacks.onMicsChanged();
            repaint();
            return;
        }
        if (hit.phaseBounds.contains(pt))
        {
            if (callbacks.onBeforeMutate)
                callbacks.onBeforeMutate("Toggle Mic Phase Invert");
            m.defaultPhaseInvert = !m.defaultPhaseInvert;
            if (callbacks.onMicsChanged)
                callbacks.onMicsChanged();
            repaint();
            return;
        }
        if (hit.scopeBounds.contains(pt))
        {
            showScopeMenu(hit.micIndex);
            return;
        }
        if (hit.busBounds.contains(pt))
        {
            showBusMenu(hit.micIndex);
            return;
        }
        if (hit.levelBarBounds.contains(pt))
        {
            if (callbacks.onBeforeMutate)
                callbacks.onBeforeMutate("Adjust Mic Default Level");
            draggingMicIdx = hit.micIndex;
            draggingLevel = true;
            draggingPan = false;
            activeDragBar = hit.levelBarBounds;
            const float norm =
                std::clamp((pt.x - activeDragBar.getX()) / std::max(1.0f, activeDragBar.getWidth()), 0.0f, 1.0f);
            m.defaultLevel = norm * 1.5f;
            if (callbacks.onMicsChanged)
                callbacks.onMicsChanged();
            repaint();
            return;
        }
        if (hit.panBarBounds.contains(pt))
        {
            if (callbacks.onBeforeMutate)
                callbacks.onBeforeMutate("Adjust Mic Default Pan");
            draggingMicIdx = hit.micIndex;
            draggingPan = true;
            draggingLevel = false;
            activeDragBar = hit.panBarBounds;
            const float norm =
                std::clamp((pt.x - activeDragBar.getX()) / std::max(1.0f, activeDragBar.getWidth()), 0.0f, 1.0f);
            m.defaultPan = norm * 2.0f - 1.0f;
            if (callbacks.onMicsChanged)
                callbacks.onMicsChanged();
            repaint();
            return;
        }
        if (hit.nameBounds.contains(pt))
        {
            promptRenameMic(hit.micIndex);
            return;
        }
    }
}

void MicsWorkspace::mouseDrag(const juce::MouseEvent &e)
{
    if (draggingMicIdx < 0 || draggingMicIdx >= static_cast<int>(project.mics.size()))
        return;
    auto &m = project.mics[static_cast<size_t>(draggingMicIdx)];
    const float norm =
        std::clamp((e.position.x - activeDragBar.getX()) / std::max(1.0f, activeDragBar.getWidth()), 0.0f, 1.0f);
    if (draggingLevel)
        m.defaultLevel = norm * 1.5f;
    else if (draggingPan)
        m.defaultPan = norm * 2.0f - 1.0f;
    repaint();
}

void MicsWorkspace::mouseUp(const juce::MouseEvent &)
{
    if (draggingMicIdx >= 0)
    {
        draggingMicIdx = -1;
        draggingLevel = false;
        draggingPan = false;
        if (callbacks.onMicsChanged)
            callbacks.onMicsChanged();
    }
}

void MicsWorkspace::mouseDoubleClick(const juce::MouseEvent &e)
{
    for (const auto &hit : micCardHits)
    {
        if (hit.micIndex < 0 || hit.micIndex >= static_cast<int>(project.mics.size()))
            continue;
        auto &m = project.mics[static_cast<size_t>(hit.micIndex)];
        if (hit.levelBarBounds.contains(e.position))
        {
            m.defaultLevel = 1.0f;
            if (callbacks.onMicsChanged)
                callbacks.onMicsChanged();
            repaint();
            return;
        }
        if (hit.panBarBounds.contains(e.position))
        {
            m.defaultPan = 0.0f;
            if (callbacks.onMicsChanged)
                callbacks.onMicsChanged();
            repaint();
            return;
        }
    }
}

void MicsWorkspace::mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &wheel)
{
    if (listViewportBounds.contains(e.position))
    {
        scrollY -= wheel.deltaY * 65.0f;
        repaint();
    }
}

void MicsWorkspace::promptAddCustomMic(bool asPieceLocal)
{
    const int selPiece = callbacks.getSelectedPieceIndex ? callbacks.getSelectedPieceIndex() : -1;
    std::string ownerId;
    std::string defaultTitle = "New Mic";
    if (asPieceLocal && selPiece >= 0 && selPiece < static_cast<int>(project.pieces.size()))
    {
        ownerId = project.pieces[static_cast<size_t>(selPiece)].id;
        defaultTitle = project.pieces[static_cast<size_t>(selPiece)].name + " Close";
    }

    auto *aw = new juce::AlertWindow("Add Microphone Bus",
                                     asPieceLocal && !ownerId.empty()
                                         ? ("Add a close mic scoped to " + juce::String(ownerId) + ":")
                                         : "Add a shared kit-wide microphone bus:",
                                     juce::MessageBoxIconType::NoIcon);
    aw->addTextEditor("name", defaultTitle, "Mic Name (e.g. Snare Top, Kick In, OH):");
    aw->addButton("Add Mono", 1, juce::KeyPress(juce::KeyPress::returnKey));
    aw->addButton("Add Stereo", 2);
    aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    aw->enterModalState(true,
                        juce::ModalCallbackFunction::create(
                            [this, aw, asPieceLocal, ownerId](int res)
                            {
                                if (res == 1 || res == 2)
                                {
                                    const std::string title = aw->getTextEditorContents("name").trim().toStdString();
                                    if (!title.empty())
                                    {
                                        if (callbacks.onBeforeMutate)
                                            callbacks.onBeforeMutate("Add Mic");
                                        const std::string id = sanitizeId(title);
                                        const std::string scope =
                                            (asPieceLocal && !ownerId.empty()) ? "piece" : "shared";
                                        project.findOrCreateMic(id, title, scope, ownerId, res == 2);
                                        if (callbacks.onMicsChanged)
                                            callbacks.onMicsChanged();
                                        if (callbacks.onToast)
                                            callbacks.onToast("Added mic: " + juce::String(title));
                                        repaint();
                                    }
                                }
                            }),
                        true);
}

void MicsWorkspace::promptRenameMic(int micIndex)
{
    if (micIndex < 0 || micIndex >= static_cast<int>(project.mics.size()))
        return;
    const auto curTitle = project.mics[static_cast<size_t>(micIndex)].title;
    auto *aw = new juce::AlertWindow(
        "Rename Microphone", "Enter display name for this mic:", juce::MessageBoxIconType::NoIcon);
    aw->addTextEditor("name", curTitle, "Mic Name:");
    aw->addButton("Rename", 1, juce::KeyPress(juce::KeyPress::returnKey));
    aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    aw->enterModalState(true,
                        juce::ModalCallbackFunction::create(
                            [this, aw, micIndex](int res)
                            {
                                if (res == 1 && micIndex >= 0 && micIndex < static_cast<int>(project.mics.size()))
                                {
                                    const std::string newTitle = aw->getTextEditorContents("name").trim().toStdString();
                                    if (!newTitle.empty())
                                    {
                                        if (callbacks.onBeforeMutate)
                                            callbacks.onBeforeMutate("Rename Mic");
                                        const std::string newId = sanitizeId(newTitle);
                                        project.renameMic(micIndex, newId);
                                        project.mics[static_cast<size_t>(micIndex)].title = newTitle;
                                        if (callbacks.onMicsChanged)
                                            callbacks.onMicsChanged();
                                        repaint();
                                    }
                                }
                            }),
                        true);
}

void MicsWorkspace::showScopeMenu(int micIndex)
{
    if (micIndex < 0 || micIndex >= static_cast<int>(project.mics.size()))
        return;
    const auto &m = project.mics[static_cast<size_t>(micIndex)];
    juce::PopupMenu menu;
    const bool isShared = (m.scope != "piece" || m.ownerPieceId.empty());
    menu.addItem(1, "Shared (All Instruments)", true, isShared);
    menu.addSeparator();
    for (size_t i = 0; i < project.pieces.size(); ++i)
    {
        const bool isOwner = (!isShared && m.ownerPieceId == project.pieces[i].id);
        menu.addItem(
            100 + static_cast<int>(i), "Close Mic for: " + juce::String(project.pieces[i].name), true, isOwner);
    }
    menu.showMenuAsync(juce::PopupMenu::Options(),
                       [this, micIndex](int res)
                       {
                           if (res <= 0 || micIndex < 0 || micIndex >= static_cast<int>(project.mics.size()))
                               return;
                           if (callbacks.onBeforeMutate)
                               callbacks.onBeforeMutate("Change Mic Scope");
                           auto &mic = project.mics[static_cast<size_t>(micIndex)];
                           if (res == 1)
                           {
                               mic.scope = "shared";
                               mic.ownerPieceId.clear();
                           }
                           else if (res >= 100 && (res - 100) < static_cast<int>(project.pieces.size()))
                           {
                               mic.scope = "piece";
                               mic.ownerPieceId = project.pieces[static_cast<size_t>(res - 100)].id;
                           }
                           if (callbacks.onMicsChanged)
                               callbacks.onMicsChanged();
                           repaint();
                       });
}

void MicsWorkspace::showBusMenu(int micIndex)
{
    if (micIndex < 0 || micIndex >= static_cast<int>(project.mics.size()))
        return;
    const int curBus = project.mics[static_cast<size_t>(micIndex)].defaultOutputBus;
    juce::PopupMenu menu;
    for (int b = 0; b < 16; ++b)
        menu.addItem(b + 1, b == 0 ? "Main 1/2" : ("Out " + formatBusLabel(b)), true, curBus == b);
    menu.showMenuAsync(juce::PopupMenu::Options(),
                       [this, micIndex](int res)
                       {
                           if (res >= 1 && res <= 16 && micIndex < static_cast<int>(project.mics.size()))
                           {
                               if (callbacks.onBeforeMutate)
                                   callbacks.onBeforeMutate("Change Mic Output Bus");
                               project.mics[static_cast<size_t>(micIndex)].defaultOutputBus = res - 1;
                               if (callbacks.onMicsChanged)
                                   callbacks.onMicsChanged();
                               repaint();
                           }
                       });
}

//==============================================================================
// ExportWorkspace
//==============================================================================
ExportWorkspace::ExportWorkspace(GlorpKitProject &proj, const Theme &themeIn, Callbacks cb)
    : project(proj), theme(themeIn), callbacks(std::move(cb))
{
    auto initEd = [&](juce::TextEditor &ed, bool multiLine = false)
    {
        ed.setMultiLine(multiLine);
        ed.setReturnKeyStartsNewLine(multiLine);
        ed.setFont(uiFont(13.0f));
        addAndMakeVisible(ed);
    };
    initEd(edTitle);
    initEd(edAuthor);
    initEd(edVersion);
    initEd(edLicense);
    initEd(edDescription, true);

    edTitle.onTextChange = [this]()
    {
        if (suppressCallbacks)
            return;
        project.title = edTitle.getText().toStdString();
        if (callbacks.onMetadataChanged)
            callbacks.onMetadataChanged();
    };
    edAuthor.onTextChange = [this]()
    {
        if (suppressCallbacks)
            return;
        project.author = edAuthor.getText().toStdString();
    };
    edVersion.onTextChange = [this]()
    {
        if (suppressCallbacks)
            return;
        project.version = edVersion.getText().toStdString();
    };
    edLicense.onTextChange = [this]()
    {
        if (suppressCallbacks)
            return;
        project.license = edLicense.getText().toStdString();
    };
    edDescription.onTextChange = [this]()
    {
        if (suppressCallbacks)
            return;
        project.description = edDescription.getText().toStdString();
    };

    setTheme(themeIn);
    syncFromProject();
}

ExportWorkspace::~ExportWorkspace()
{
    stopTimer();
    cancelRequested.store(true);
    if (exportThread.joinable())
        exportThread.join();
}

void ExportWorkspace::setTheme(const Theme &t)
{
    theme = t;
    for (auto *ed : {&edTitle, &edAuthor, &edVersion, &edLicense, &edDescription})
    {
        ed->setColour(juce::TextEditor::backgroundColourId, theme.trough);
        ed->setColour(juce::TextEditor::textColourId, theme.ink);
        ed->setColour(juce::TextEditor::outlineColourId, theme.panelEdge);
        ed->setColour(juce::TextEditor::focusedOutlineColourId, theme.accent);
        ed->applyColourToAllText(theme.ink);
    }
    repaint();
}

void ExportWorkspace::syncFromProject()
{
    suppressCallbacks = true;
    edTitle.setText(project.title, juce::dontSendNotification);
    edAuthor.setText(project.author, juce::dontSendNotification);
    edVersion.setText(project.version, juce::dontSendNotification);
    edLicense.setText(project.license, juce::dontSendNotification);
    edDescription.setText(project.description, juce::dontSendNotification);
    suppressCallbacks = false;
    runAudit();
}

void ExportWorkspace::runAudit()
{
    auditReport = project.auditKit();
    repaint();
}

void ExportWorkspace::resized()
{
    auto area = getLocalBounds().toFloat().reduced(12.0f, 10.0f);
    actionBarBounds = area.removeFromBottom(74.0f);
    area.removeFromBottom(10.0f);

    const float leftW = std::round(area.getWidth() * 0.42f);
    metaCardBounds = area.removeFromLeft(leftW);
    area.removeFromLeft(12.0f);
    auditCardBounds = area;

    const float fx = metaCardBounds.getX() + 14.0f;
    const float fw = metaCardBounds.getWidth() - 28.0f;
    float y = metaCardBounds.getY() + 44.0f;

    edTitle.setBounds(juce::Rectangle<float>(fx, y + 18.0f, fw, 28.0f).toNearestInt());
    y += 56.0f;
    edAuthor.setBounds(juce::Rectangle<float>(fx, y + 18.0f, fw, 28.0f).toNearestInt());
    y += 56.0f;
    const float halfW = (fw - 10.0f) * 0.5f;
    edVersion.setBounds(juce::Rectangle<float>(fx, y + 18.0f, halfW, 28.0f).toNearestInt());
    edLicense.setBounds(juce::Rectangle<float>(fx + halfW + 10.0f, y + 18.0f, halfW, 28.0f).toNearestInt());
    y += 58.0f;

    btnSampleRate = {fx, y + 18.0f, halfW, 30.0f};
    btnGlowSwatch = {fx + halfW + 10.0f, y + 18.0f, halfW, 30.0f};
    y += 60.0f;

    const float descH = std::max(64.0f, metaCardBounds.getBottom() - 14.0f - (y + 18.0f));
    edDescription.setBounds(juce::Rectangle<float>(fx, y + 18.0f, fw, descH).toNearestInt());

    btnReAudit = {auditCardBounds.getRight() - 104.0f, auditCardBounds.getY() + 10.0f, 92.0f, 26.0f};
    btnRelinkFolder = {btnReAudit.getX() - 134.0f, auditCardBounds.getY() + 10.0f, 126.0f, 26.0f};
    issuesListBounds = auditCardBounds.reduced(12.0f, 12.0f).withTrimmedTop(104.0f);

    btnBuildKit = {actionBarBounds.getRight() - 210.0f, actionBarBounds.getY() + 18.0f, 196.0f, 38.0f};
    btnSaveProj = {btnBuildKit.getX() - 206.0f, actionBarBounds.getY() + 18.0f, 196.0f, 38.0f};
    btnCancelBuild = {actionBarBounds.getRight() - 104.0f, actionBarBounds.getY() + 18.0f, 90.0f, 38.0f};
}

void ExportWorkspace::paint(juce::Graphics &g)
{
    g.fillAll(theme.background);

    // 1. Metadata card
    g.setColour(theme.panel);
    g.fillRoundedRectangle(metaCardBounds, 8.0f);
    g.setColour(theme.panelEdge.withAlpha(0.7f));
    g.drawRoundedRectangle(metaCardBounds, 8.0f, 1.0f);

    g.setColour(theme.ink);
    g.setFont(displayFont(14.5f));
    g.drawText("KIT METADATA & SETTINGS",
               metaCardBounds.getX() + 14.0f,
               metaCardBounds.getY() + 12.0f,
               metaCardBounds.getWidth() - 28.0f,
               22.0f,
               juce::Justification::centredLeft,
               false);

    auto drawFieldLabel = [&](const juce::Rectangle<int> &edBounds, const juce::String &lbl)
    {
        g.setColour(theme.inkSoft);
        g.setFont(displayFont(10.5f));
        g.drawText(lbl,
                   edBounds.getX(),
                   edBounds.getY() - 16,
                   edBounds.getWidth(),
                   14,
                   juce::Justification::centredLeft,
                   false);
    };
    drawFieldLabel(edTitle.getBounds(), "KIT TITLE");
    drawFieldLabel(edAuthor.getBounds(), "AUTHOR / STUDIO");
    drawFieldLabel(edVersion.getBounds(), "VERSION");
    drawFieldLabel(edLicense.getBounds(), "LICENSE");
    drawFieldLabel(edDescription.getBounds(), "DESCRIPTION");

    g.setColour(theme.inkSoft);
    g.setFont(displayFont(10.5f));
    g.drawText("SAMPLE RATE",
               static_cast<int>(btnSampleRate.getX()),
               static_cast<int>(btnSampleRate.getY()) - 16,
               static_cast<int>(btnSampleRate.getWidth()),
               14,
               juce::Justification::centredLeft,
               false);
    g.drawText("HIT GLOW COLOR",
               static_cast<int>(btnGlowSwatch.getX()),
               static_cast<int>(btnGlowSwatch.getY()) - 16,
               static_cast<int>(btnGlowSwatch.getWidth()),
               14,
               juce::Justification::centredLeft,
               false);

    drawFlatBtn(
        g, btnSampleRate, juce::String(project.sampleRate) + " Hz  v", theme.trough, theme.panelEdge, theme.ink, 11.5f);

    g.setColour(theme.trough);
    g.fillRoundedRectangle(btnGlowSwatch, 5.0f);
    g.setColour(theme.panelEdge);
    g.drawRoundedRectangle(btnGlowSwatch, 5.0f, 1.0f);
    juce::Rectangle<float> sw {btnGlowSwatch.getX() + 8.0f, btnGlowSwatch.getY() + 6.0f, 18.0f, 18.0f};
    g.setColour(parseHexSafe(project.hitGlowColor));
    g.fillRoundedRectangle(sw, 4.0f);
    g.setColour(theme.ink);
    g.setFont(displayFont(11.0f));
    g.drawText(juce::String(project.hitGlowColor).toUpperCase(),
               sw.getRight() + 8.0f,
               btnGlowSwatch.getY(),
               btnGlowSwatch.getRight() - sw.getRight() - 12.0f,
               btnGlowSwatch.getHeight(),
               juce::Justification::centredLeft,
               false);

    // 2. Audit Card
    g.setColour(theme.panel);
    g.fillRoundedRectangle(auditCardBounds, 8.0f);
    g.setColour(theme.panelEdge.withAlpha(0.7f));
    g.drawRoundedRectangle(auditCardBounds, 8.0f, 1.0f);

    g.setColour(theme.ink);
    g.setFont(displayFont(14.5f));
    g.drawText("PRE-FLIGHT HEALTH & COMPLETENESS AUDIT",
               auditCardBounds.getX() + 14.0f,
               auditCardBounds.getY() + 12.0f,
               std::max(140.0f, btnRelinkFolder.getX() - auditCardBounds.getX() - 18.0f),
               22.0f,
               juce::Justification::centredLeft,
               true);

    drawFlatBtn(g, btnRelinkFolder, "Relink Folder...", theme.trough, theme.panelEdge, theme.ink, 11.0f);
    drawFlatBtn(g, btnReAudit, "Re-Scan", theme.trough, theme.panelEdge, theme.ink, 11.0f);

    // 5 KPI tiles
    const float kpiY = auditCardBounds.getY() + 46.0f;
    const float kpiW = (auditCardBounds.getWidth() - 24.0f - 4.0f * 8.0f) / 5.0f;
    struct Kpi
    {
        const char *label;
        juce::String value;
        juce::Colour accent;
    };
    const Kpi kpis[5] = {{"PIECES", juce::String(auditReport.pieceCount), theme.accent},
                         {"ZONES", juce::String(auditReport.zoneCount), theme.accent},
                         {"HITS", juce::String(auditReport.hitCount), theme.accent},
                         {"AUDIO FILES", juce::String(auditReport.totalSampleFiles), theme.accent},
                         {"EST. SIZE", formatBytesShort(auditReport.estimatedArchiveBytes), juce::Colour(0xff2ecc71)}};

    for (int i = 0; i < 5; ++i)
    {
        juce::Rectangle<float> kr {
            auditCardBounds.getX() + 12.0f + static_cast<float>(i) * (kpiW + 8.0f), kpiY, kpiW, 54.0f};
        g.setColour(theme.trough);
        g.fillRoundedRectangle(kr, 6.0f);
        g.setColour(theme.panelEdge.withAlpha(0.7f));
        g.drawRoundedRectangle(kr, 6.0f, 1.0f);
        g.setColour(theme.inkSoft);
        g.setFont(displayFont(9.5f));
        g.drawText(kpis[i].label, kr.withHeight(20.0f).reduced(6.0f, 2.0f), juce::Justification::centred, false);
        g.setColour(kpis[i].accent);
        g.setFont(displayFont(16.0f));
        g.drawText(kpis[i].value, kr.withTrimmedTop(18.0f), juce::Justification::centred, true);
    }

    // Issues list
    g.setColour(theme.trough);
    g.fillRoundedRectangle(issuesListBounds, 6.0f);
    g.setColour(theme.panelEdge.withAlpha(0.7f));
    g.drawRoundedRectangle(issuesListBounds, 6.0f, 1.0f);

    issueRowHits.clear();
    if (auditReport.issues.empty())
    {
        g.setColour(juce::Colour(0xff2ecc71));
        g.setFont(displayFont(14.0f));
        g.drawText("All checks passed! Every sample file, mic layer, and MIDI note is ready to pack.",
                   issuesListBounds.reduced(16.0f),
                   juce::Justification::centred,
                   true);
    }
    else
    {
        auto inner = issuesListBounds.reduced(8.0f, 8.0f);
        const float rowH = 30.0f;
        const float totalH = static_cast<float>(auditReport.issues.size()) * rowH;
        issuesScrollY = juce::jlimit(0.0f, std::max(0.0f, totalH - inner.getHeight()), issuesScrollY);

        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(inner.toNearestInt());

        float y = inner.getY() - issuesScrollY;
        for (const auto &iss : auditReport.issues)
        {
            juce::Rectangle<float> r {inner.getX(), y, inner.getWidth(), rowH - 4.0f};
            if (r.getBottom() >= inner.getY() && r.getY() <= inner.getBottom())
            {
                const juce::Colour sevCol = (iss.severity == KitAuditIssue::Severity::error) ? juce::Colour(0xffef4444)
                                                                                             : juce::Colour(0xfff59e0b);
                g.setColour(theme.panel);
                g.fillRoundedRectangle(r, 4.0f);
                g.setColour(sevCol.withAlpha(0.55f));
                g.drawRoundedRectangle(r, 4.0f, 1.0f);

                juce::Rectangle<float> badge {r.getX() + 6.0f, r.getY() + 4.0f, 94.0f, r.getHeight() - 8.0f};
                g.setColour(sevCol.withAlpha(0.20f));
                g.fillRoundedRectangle(badge, 3.0f);
                g.setColour(sevCol);
                g.setFont(displayFont(9.5f));
                g.drawText(juce::String(iss.category).toUpperCase(), badge, juce::Justification::centred, true);

                g.setColour(theme.ink);
                g.setFont(uiFont(11.5f));
                g.drawText(iss.message,
                           badge.getRight() + 8.0f,
                           r.getY(),
                           r.getRight() - badge.getRight() - 14.0f,
                           r.getHeight(),
                           juce::Justification::centredLeft,
                           true);

                issueRowHits.push_back({iss.pieceIndex, iss.zoneIndex, r});
            }
            y += rowH;
        }
    }

    // 3. Bottom Action / Progress Bar
    g.setColour(theme.panel);
    g.fillRoundedRectangle(actionBarBounds, 8.0f);
    g.setColour(theme.panelEdge.withAlpha(0.7f));
    g.drawRoundedRectangle(actionBarBounds, 8.0f, 1.0f);

    if (exporting.load())
    {
        ExportProgress snap;
        {
            std::lock_guard<std::mutex> lk(progressMutex);
            snap = liveProgress;
        }
        const float frac =
            (snap.totalFiles > 0)
                ? std::clamp(static_cast<float>(snap.currentFile) / static_cast<float>(snap.totalFiles), 0.0f, 1.0f)
                : 0.0f;
        juce::Rectangle<float> barArea {actionBarBounds.getX() + 16.0f,
                                        actionBarBounds.getY() + 36.0f,
                                        btnCancelBuild.getX() - actionBarBounds.getX() - 32.0f,
                                        18.0f};
        g.setColour(theme.trough);
        g.fillRoundedRectangle(barArea, 5.0f);
        g.setColour(theme.accent);
        g.fillRoundedRectangle(barArea.withWidth(std::max(8.0f, barArea.getWidth() * frac)), 5.0f);

        g.setColour(theme.ink);
        g.setFont(displayFont(12.0f));
        const juce::String pStr = "Packing .glorpkit (" + juce::String(snap.currentFile) + " / "
                                  + juce::String(snap.totalFiles) + " files | " + formatBytesShort(snap.bytesWritten)
                                  + ") - " + juce::String(snap.currentItem);
        g.drawText(pStr,
                   actionBarBounds.getX() + 16.0f,
                   actionBarBounds.getY() + 12.0f,
                   barArea.getWidth(),
                   18.0f,
                   juce::Justification::centredLeft,
                   true);

        drawFlatBtn(g,
                    btnCancelBuild,
                    "Cancel",
                    juce::Colour(0xffef4444).withAlpha(0.22f),
                    juce::Colour(0xffef4444),
                    theme.ink,
                    12.0f);
    }
    else
    {
        g.setColour(theme.ink);
        g.setFont(displayFont(12.5f));
        const juce::String projInfo = project.projectFilePath.empty()
                                          ? "Workspace not yet saved to .glorpproj"
                                          : ("Workspace: " + juce::File(project.projectFilePath).getFileName());
        g.drawText(projInfo,
                   actionBarBounds.getX() + 16.0f,
                   actionBarBounds.getY() + 14.0f,
                   std::max(120.0f, btnSaveProj.getX() - actionBarBounds.getX() - 28.0f),
                   20.0f,
                   juce::Justification::centredLeft,
                   true);

        g.setColour(theme.inkSoft);
        g.setFont(uiFont(11.5f));
        const juce::String statusMsg =
            lastExportMessage.empty()
                ? "Save .glorpproj for instant editing; Build .glorpkit for zero-copy playback in GlorpDrums."
                : juce::String(lastExportMessage);
        g.drawText(statusMsg,
                   actionBarBounds.getX() + 16.0f,
                   actionBarBounds.getY() + 38.0f,
                   std::max(120.0f, btnSaveProj.getX() - actionBarBounds.getX() - 28.0f),
                   20.0f,
                   juce::Justification::centredLeft,
                   true);

        drawFlatBtn(g, btnSaveProj, "Save Workspace (.glorpproj)", theme.trough, theme.panelEdge, theme.ink, 12.0f);
        drawFlatBtn(
            g, btnBuildKit, "Build .glorpkit Package...", theme.accent, theme.accent, juce::Colours::white, 12.5f);
    }
}

void ExportWorkspace::mouseDown(const juce::MouseEvent &e)
{
    const auto pt = e.position;

    if (exporting.load())
    {
        if (btnCancelBuild.contains(pt))
            cancelRequested.store(true);
        return;
    }

    if (btnSampleRate.contains(pt))
    {
        showSampleRateMenu();
        return;
    }
    if (btnGlowSwatch.contains(pt))
    {
        if (callbacks.onPickGlowColor)
            callbacks.onPickGlowColor();
        return;
    }
    if (btnReAudit.contains(pt))
    {
        runAudit();
        if (callbacks.onToast)
            callbacks.onToast("Health audit refreshed");
        return;
    }
    if (btnRelinkFolder.contains(pt))
    {
        promptRelinkFolder();
        return;
    }
    if (btnSaveProj.contains(pt))
    {
        if (callbacks.onSaveProject)
            callbacks.onSaveProject();
        return;
    }
    if (btnBuildKit.contains(pt))
    {
        promptBuildGlorpKit();
        return;
    }

    for (const auto &row : issueRowHits)
    {
        if (row.bounds.contains(pt) && row.pieceIdx >= 0)
        {
            if (callbacks.onJumpToZone)
                callbacks.onJumpToZone(row.pieceIdx, std::max(0, row.zoneIdx));
            return;
        }
    }
}

void ExportWorkspace::mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &wheel)
{
    if (issuesListBounds.contains(e.position))
    {
        issuesScrollY -= wheel.deltaY * 55.0f;
        repaint();
    }
}

void ExportWorkspace::showSampleRateMenu()
{
    juce::PopupMenu menu;
    const int rates[4] = {44100, 48000, 88200, 96000};
    for (int i = 0; i < 4; ++i)
        menu.addItem(i + 1, juce::String(rates[i]) + " Hz", true, project.sampleRate == rates[i]);
    menu.showMenuAsync(juce::PopupMenu::Options(),
                       [this, rates](int res)
                       {
                           if (res >= 1 && res <= 4)
                           {
                               project.sampleRate = rates[res - 1];
                               if (callbacks.onMetadataChanged)
                                   callbacks.onMetadataChanged();
                               repaint();
                           }
                       });
}

void ExportWorkspace::promptRelinkFolder()
{
    auto chooser = std::make_shared<juce::FileChooser>("Select Folder Containing Source Samples", juce::File());
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                         [this, chooser](const juce::FileChooser &fc)
                         {
                             auto dir = fc.getResult();
                             if (dir.isDirectory())
                             {
                                 const bool ok =
                                     project.relinkSamplesFromDirectory(dir.getFullPathName().toStdString());
                                 runAudit();
                                 if (callbacks.onRelinkCompleted)
                                     callbacks.onRelinkCompleted();
                                 if (callbacks.onToast)
                                     callbacks.onToast(ok ? "Relinked missing sample paths from " + dir.getFileName()
                                                          : "No missing files matched in " + dir.getFileName());
                             }
                         });
}

void ExportWorkspace::promptBuildGlorpKit()
{
    juce::String defaultStem = juce::String(project.title).trim();
    if (defaultStem.isEmpty() || defaultStem == "Untitled Kit")
        defaultStem = "Custom_DrumKit";
    defaultStem = defaultStem.replaceCharacter(' ', '_');

    juce::File defaultFile =
        juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(defaultStem + ".glorpkit");
    auto chooser = std::make_shared<juce::FileChooser>("Build .glorpkit v3.0 Package", defaultFile, "*.glorpkit");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                             | juce::FileBrowserComponent::warnAboutOverwriting,
                         [this, chooser](const juce::FileChooser &fc)
                         {
                             auto f = fc.getResult();
                             if (f != juce::File())
                                 startBackgroundExport(f.withFileExtension(".glorpkit"));
                         });
}

void ExportWorkspace::startBackgroundExport(const juce::File &targetFile)
{
    if (exporting.load())
        return;
    if (exportThread.joinable())
        exportThread.join();

    // Snapshot project on UI thread so background export is 100% thread-safe!
    GlorpKitProject snapshot = project;
    if (snapshot.title.empty() || snapshot.title == "Untitled Kit")
        snapshot.title = targetFile.getFileNameWithoutExtension().replaceCharacter('_', ' ').toStdString();

    const std::string outPath = targetFile.getFullPathName().toStdString();
    exporting.store(true);
    cancelRequested.store(false);
    exportJustFinished.store(false);
    exportSucceeded.store(false);
    {
        std::lock_guard<std::mutex> lk(progressMutex);
        liveProgress = {};
        liveProgress.currentItem = "Preparing archive...";
    }
    startTimerHz(20);

    exportThread = std::thread(
        [this, snap = std::move(snapshot), outPath]()
        {
            std::string err;
            const bool ok = snap.exportToGlorpKit(
                outPath,
                err,
                [this](const ExportProgress &p)
                {
                    std::lock_guard<std::mutex> lk(progressMutex);
                    liveProgress = p;
                },
                &cancelRequested);
            {
                std::lock_guard<std::mutex> lk(progressMutex);
                lastExportMessage = ok ? ("Built " + juce::File(outPath).getFileName().toStdString() + " successfully!")
                                       : ("Build stopped: " + err);
            }
            exportSucceeded.store(ok);
            exporting.store(false);
            exportJustFinished.store(true);
        });
}

void ExportWorkspace::timerCallback()
{
    if (exportJustFinished.exchange(false))
    {
        stopTimer();
        if (exportThread.joinable())
            exportThread.join();
        std::string msg;
        {
            std::lock_guard<std::mutex> lk(progressMutex);
            msg = lastExportMessage;
        }
        if (callbacks.onToast)
            callbacks.onToast(juce::String(msg));
    }
    repaint();
}

} // namespace glorp
