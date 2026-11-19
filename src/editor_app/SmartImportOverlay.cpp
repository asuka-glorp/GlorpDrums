/*
    SmartImportOverlay.cpp - Interactive preview modal for SmartFolderImporter.
*/

#include "SmartImportOverlay.h"

#include <algorithm>
#include <cstdio>

namespace glorp
{

namespace
{
juce::String formatBytesHuman(int64_t bytes)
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
} // namespace

SmartImportOverlay::SmartImportOverlay(ImportPlan initialPlan,
                                       const Theme &themeIn,
                                       std::function<void(const ImportPlan &, bool replaceExisting)> onConfirmIn,
                                       std::function<void()> onCancelIn)
    : plan(std::move(initialPlan)), theme(themeIn), onConfirm(std::move(onConfirmIn)), onCancel(std::move(onCancelIn))
{
    setInterceptsMouseClicks(true, true);
}

void SmartImportOverlay::setTheme(const Theme &t)
{
    theme = t;
    repaint();
}

void SmartImportOverlay::resized()
{
    auto full = getLocalBounds().toFloat();
    const float w = std::min(1040.0f, full.getWidth() - 48.0f);
    const float h = std::min(700.0f, full.getHeight() - 48.0f);
    modalBounds = {(full.getWidth() - w) * 0.5f, (full.getHeight() - h) * 0.5f, w, h};

    patternBarBounds = {modalBounds.getX() + 18.0f, modalBounds.getY() + 68.0f, modalBounds.getWidth() - 36.0f, 34.0f};
    const float bodyTop = patternBarBounds.getBottom() + 12.0f;
    const float bodyH = modalBounds.getBottom() - 64.0f - bodyTop;
    const float leftW = std::round((modalBounds.getWidth() - 48.0f) * 0.45f);
    micsPaneBounds = {modalBounds.getX() + 18.0f, bodyTop, leftW, bodyH};
    piecesPaneBounds = {micsPaneBounds.getRight() + 12.0f,
                        bodyTop,
                        modalBounds.getRight() - 18.0f - (micsPaneBounds.getRight() + 12.0f),
                        bodyH};

    const float footY = modalBounds.getBottom() - 48.0f;
    btnConfirm = {modalBounds.getRight() - 164.0f, footY, 146.0f, 34.0f};
    btnCancel = {btnConfirm.getX() - 104.0f, footY, 94.0f, 34.0f};
    btnModeToggle = {modalBounds.getX() + 18.0f, footY, 224.0f, 34.0f};
}

void SmartImportOverlay::paint(juce::Graphics &g)
{
    g.setColour(juce::Colours::black.withAlpha(0.68f));
    g.fillRect(getLocalBounds());

    // Modal card
    g.setColour(theme.panel);
    g.fillRoundedRectangle(modalBounds, 10.0f);
    g.setColour(theme.panelEdge);
    g.drawRoundedRectangle(modalBounds, 10.0f, 1.5f);

    // Header
    g.setColour(theme.ink);
    g.setFont(displayFont(19.0f));
    g.drawText("SMART FOLDER IMPORT",
               modalBounds.getX() + 18.0f,
               modalBounds.getY() + 14.0f,
               340.0f,
               24.0f,
               juce::Justification::centredLeft,
               false);

    int sharedCount = 0, closeCount = 0;
    for (const auto &m : plan.mics)
        if (m.included)
            (m.scope == "shared" ? sharedCount : closeCount)++;

    int totalZones = 0;
    for (const auto &p : plan.pieces)
        if (p.included)
            for (const auto &z : p.zones)
                if (z.included)
                    ++totalZones;

    g.setColour(theme.inkSoft);
    g.setFont(uiFont(12.5f));
    const juce::String dot = juce::String::fromUTF8("  \xc2\xb7  ");
    const juce::String sub = juce::String(plan.pieces.size()) + " Pieces" + dot + juce::String(totalZones) + " Zones"
                             + dot + juce::String(sharedCount) + " Shared + " + juce::String(closeCount) + " Close Mics"
                             + dot + juce::String(plan.totalAudioFiles) + " Audio Files ("
                             + formatBytesHuman(plan.totalBytes) + ")" + dot + juce::String(plan.detectedSampleRate)
                             + " Hz";
    g.drawText(sub,
               modalBounds.getX() + 18.0f,
               modalBounds.getY() + 40.0f,
               modalBounds.getWidth() - 36.0f,
               20.0f,
               juce::Justification::centredLeft,
               true);

    // Pattern selector row
    g.setColour(theme.trough);
    g.fillRoundedRectangle(patternBarBounds, 6.0f);
    g.setColour(theme.panelEdge.withAlpha(0.7f));
    g.drawRoundedRectangle(patternBarBounds, 6.0f, 1.0f);

    g.setColour(theme.inkSoft);
    g.setFont(displayFont(11.0f));
    g.drawText("FOLDER PATTERN:",
               patternBarBounds.getX() + 10.0f,
               patternBarBounds.getY(),
               112.0f,
               patternBarBounds.getHeight(),
               juce::Justification::centredLeft,
               false);

    patternBtnHits.clear();
    const ImportFolderPattern patterns[5] = {ImportFolderPattern::autoDetect,
                                             ImportFolderPattern::instrumentZoneMic,
                                             ImportFolderPattern::instrumentMic,
                                             ImportFolderPattern::micInstrumentZone,
                                             ImportFolderPattern::filenameTokens};
    float px = patternBarBounds.getX() + 124.0f;
    const float availPatW = patternBarBounds.getRight() - 8.0f - px;
    const float pw = (availPatW - 4.0f * 6.0f) / 5.0f;

    for (int i = 0; i < 5; ++i)
    {
        juce::Rectangle<float> r {px, patternBarBounds.getY() + 4.0f, pw, patternBarBounds.getHeight() - 8.0f};
        const bool isReq = (plan.requestedPattern == patterns[i]);
        const bool isEff =
            (plan.requestedPattern == ImportFolderPattern::autoDetect && plan.detectedPattern == patterns[i]);
        g.setColour(isReq ? theme.accent : (isEff ? theme.accent.withAlpha(0.24f) : theme.panel));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(isReq ? theme.accent : theme.panelEdge.withAlpha(0.7f));
        g.drawRoundedRectangle(r, 5.0f, 1.0f);
        g.setColour(isReq ? juce::Colours::white : theme.ink);
        g.setFont(displayFont(11.0f));
        g.drawText(SmartFolderImporter::patternDisplayName(patterns[i]),
                   r.reduced(4.0f, 0.0f),
                   juce::Justification::centred,
                   true);
        patternBtnHits.push_back({patterns[i], r});
        px += pw + 6.0f;
    }

    // Left pane: Detected Mics (Shared vs Piece-Local, Stereo vs Mono)
    g.setColour(theme.trough);
    g.fillRoundedRectangle(micsPaneBounds, 8.0f);
    g.setColour(theme.panelEdge.withAlpha(0.7f));
    g.drawRoundedRectangle(micsPaneBounds, 8.0f, 1.0f);

    g.setColour(theme.ink);
    g.setFont(displayFont(12.0f));
    g.drawText("DETECTED MICROPHONES (CLICK PILLS TO TOGGLE SCOPE / STEREO)",
               micsPaneBounds.getX() + 12.0f,
               micsPaneBounds.getY() + 8.0f,
               micsPaneBounds.getWidth() - 24.0f,
               20.0f,
               juce::Justification::centredLeft,
               true);

    micRowHits.clear();
    {
        auto listArea = micsPaneBounds.withTrimmedTop(32.0f).reduced(8.0f, 6.0f);
        const float rowH = 34.0f;
        const float totalH = static_cast<float>(plan.mics.size()) * rowH;
        micScrollY = juce::jlimit(0.0f, std::max(0.0f, totalH - listArea.getHeight()), micScrollY);

        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(listArea.toNearestInt());

        float y = listArea.getY() - micScrollY;
        for (size_t i = 0; i < plan.mics.size(); ++i)
        {
            const auto &m = plan.mics[i];
            juce::Rectangle<float> r {listArea.getX(), y, listArea.getWidth(), rowH - 4.0f};
            if (r.getBottom() >= listArea.getY() && r.getY() <= listArea.getBottom())
            {
                g.setColour(m.included ? theme.panel : theme.panel.withAlpha(0.45f));
                g.fillRoundedRectangle(r, 5.0f);
                g.setColour(theme.panelEdge.withAlpha(0.7f));
                g.drawRoundedRectangle(r, 5.0f, 1.0f);

                juce::Rectangle<float> chk {r.getX() + 6.0f, r.getY() + 6.0f, 18.0f, 18.0f};
                g.setColour(m.included ? theme.accent : theme.trough);
                g.fillRoundedRectangle(chk, 4.0f);
                g.setColour(m.included ? theme.accent : theme.panelEdge);
                g.drawRoundedRectangle(chk, 4.0f, 1.0f);
                if (m.included)
                {
                    g.setColour(juce::Colours::white);
                    g.setFont(displayFont(11.0f));
                    g.drawText("v", chk, juce::Justification::centred, false);
                }

                juce::Rectangle<float> stBtn {r.getRight() - 62.0f, r.getY() + 5.0f, 56.0f, 20.0f};
                g.setColour(m.stereo ? theme.accent.withAlpha(0.24f) : theme.trough);
                g.fillRoundedRectangle(stBtn, 4.0f);
                g.setColour(m.stereo ? theme.accent : theme.panelEdge);
                g.drawRoundedRectangle(stBtn, 4.0f, 1.0f);
                g.setColour(theme.ink);
                g.setFont(displayFont(10.0f));
                g.drawText(m.stereo ? "STEREO" : "MONO", stBtn, juce::Justification::centred, false);

                juce::Rectangle<float> scBtn {stBtn.getX() - 96.0f, r.getY() + 5.0f, 90.0f, 20.0f};
                const bool isShared = (m.scope == "shared");
                g.setColour(isShared ? juce::Colour(0xff2ecc71).withAlpha(0.20f)
                                     : juce::Colour(0xfff59e0b).withAlpha(0.20f));
                g.fillRoundedRectangle(scBtn, 4.0f);
                g.setColour(isShared ? juce::Colour(0xff2ecc71) : juce::Colour(0xfff59e0b));
                g.drawRoundedRectangle(scBtn, 4.0f, 1.0f);
                g.setColour(theme.ink);
                g.setFont(displayFont(9.5f));
                const juce::String scLbl =
                    isShared ? "SHARED" : ("CLOSE: " + juce::String(m.ownerPieceId).toUpperCase());
                g.drawText(scLbl, scBtn.reduced(3.0f, 0.0f), juce::Justification::centred, true);

                g.setColour(m.included ? theme.ink : theme.inkSoft);
                g.setFont(uiFont(12.5f));
                g.drawText(juce::String(m.title) + " (" + juce::String(m.fileCount) + ")",
                           chk.getRight() + 8.0f,
                           r.getY(),
                           scBtn.getX() - (chk.getRight() + 14.0f),
                           r.getHeight(),
                           juce::Justification::centredLeft,
                           true);

                micRowHits.push_back({static_cast<int>(i), chk, scBtn, stBtn});
            }
            y += rowH;
        }
    }

    // Right pane: Detected Pieces & Zones
    g.setColour(theme.trough);
    g.fillRoundedRectangle(piecesPaneBounds, 8.0f);
    g.setColour(theme.panelEdge.withAlpha(0.7f));
    g.drawRoundedRectangle(piecesPaneBounds, 8.0f, 1.0f);

    g.setColour(theme.ink);
    g.setFont(displayFont(12.0f));
    g.drawText("DETECTED INSTRUMENTS, ZONES & ALIGNED GRIDS",
               piecesPaneBounds.getX() + 12.0f,
               piecesPaneBounds.getY() + 8.0f,
               piecesPaneBounds.getWidth() - 24.0f,
               20.0f,
               juce::Justification::centredLeft,
               true);

    pieceRowHits.clear();
    {
        auto listArea = piecesPaneBounds.withTrimmedTop(32.0f).reduced(8.0f, 6.0f);
        float totalH = 0.0f;
        for (const auto &p : plan.pieces)
            totalH += 30.0f + static_cast<float>(p.zones.size()) * 26.0f + 6.0f;
        pieceScrollY = juce::jlimit(0.0f, std::max(0.0f, totalH - listArea.getHeight()), pieceScrollY);

        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(listArea.toNearestInt());

        float y = listArea.getY() - pieceScrollY;
        for (size_t pi = 0; pi < plan.pieces.size(); ++pi)
        {
            const auto &p = plan.pieces[pi];
            juce::Rectangle<float> pr {listArea.getX(), y, listArea.getWidth(), 28.0f};
            if (pr.getBottom() >= listArea.getY() && pr.getY() <= listArea.getBottom())
            {
                g.setColour(theme.panel);
                g.fillRoundedRectangle(pr, 5.0f);
                g.setColour(theme.panelEdge);
                g.drawRoundedRectangle(pr, 5.0f, 1.0f);

                juce::Rectangle<float> chk {pr.getX() + 6.0f, pr.getY() + 5.0f, 18.0f, 18.0f};
                g.setColour(p.included ? theme.accent : theme.trough);
                g.fillRoundedRectangle(chk, 4.0f);
                g.setColour(p.included ? theme.accent : theme.panelEdge);
                g.drawRoundedRectangle(chk, 4.0f, 1.0f);
                if (p.included)
                {
                    g.setColour(juce::Colours::white);
                    g.setFont(displayFont(11.0f));
                    g.drawText("v", chk, juce::Justification::centred, false);
                }

                g.setColour(p.included ? theme.ink : theme.inkSoft);
                g.setFont(displayFont(12.5f));
                g.drawText(juce::String(p.name) + "  (" + juce::String(p.zones.size()) + " zone"
                               + (p.zones.size() == 1 ? ")" : "s)"),
                           chk.getRight() + 8.0f,
                           pr.getY(),
                           pr.getWidth() - 38.0f,
                           pr.getHeight(),
                           juce::Justification::centredLeft,
                           true);

                pieceRowHits.push_back({static_cast<int>(pi), -1, chk});
            }
            y += 30.0f;

            for (size_t zi = 0; zi < p.zones.size(); ++zi)
            {
                const auto &z = p.zones[zi];
                juce::Rectangle<float> zr {listArea.getX() + 18.0f, y, listArea.getWidth() - 18.0f, 23.0f};
                if (zr.getBottom() >= listArea.getY() && zr.getY() <= listArea.getBottom())
                {
                    g.setColour(theme.panel.withAlpha(0.65f));
                    g.fillRoundedRectangle(zr, 4.0f);

                    juce::Rectangle<float> zchk {zr.getX() + 5.0f, zr.getY() + 4.0f, 15.0f, 15.0f};
                    const bool zActive = p.included && z.included;
                    g.setColour(zActive ? theme.accent.withAlpha(0.8f) : theme.trough);
                    g.fillRoundedRectangle(zchk, 3.0f);

                    g.setColour(zActive ? theme.ink : theme.inkSoft);
                    g.setFont(uiFont(11.5f));
                    const juce::String zSummary =
                        juce::String(z.name) + juce::String::fromUTF8("   \xc2\xb7   ")
                        + juce::String(z.numVelocityLayers) + " Vel x " + juce::String(z.numRoundRobins) + " RR ("
                        + juce::String(z.hits.size()) + " hits)" + juce::String::fromUTF8("   \xc2\xb7   ")
                        + juce::String(z.micIdsPresent.size()) + " mics";
                    g.drawText(zSummary,
                               zchk.getRight() + 8.0f,
                               zr.getY(),
                               zr.getWidth() - 32.0f,
                               zr.getHeight(),
                               juce::Justification::centredLeft,
                               true);

                    pieceRowHits.push_back({static_cast<int>(pi), static_cast<int>(zi), zchk});
                }
                y += 26.0f;
            }
            y += 6.0f;
        }
    }

    // Footer buttons
    g.setColour(theme.trough);
    g.fillRoundedRectangle(btnModeToggle, 6.0f);
    g.setColour(theme.panelEdge);
    g.drawRoundedRectangle(btnModeToggle, 6.0f, 1.0f);
    g.setColour(theme.ink);
    g.setFont(displayFont(11.5f));
    g.drawText(replaceExisting ? "Mode: Replace Current Kit" : "Mode: Merge into Current Kit",
               btnModeToggle,
               juce::Justification::centred,
               false);

    g.setColour(theme.trough);
    g.fillRoundedRectangle(btnCancel, 6.0f);
    g.setColour(theme.panelEdge);
    g.drawRoundedRectangle(btnCancel, 6.0f, 1.0f);
    g.setColour(theme.ink);
    g.setFont(displayFont(12.5f));
    g.drawText("Cancel", btnCancel, juce::Justification::centred, false);

    g.setColour(theme.accent);
    g.fillRoundedRectangle(btnConfirm, 6.0f);
    g.setColour(juce::Colours::white);
    g.setFont(displayFont(12.5f));
    g.drawText("Import Kit", btnConfirm, juce::Justification::centred, false);
}

void SmartImportOverlay::mouseDown(const juce::MouseEvent &e)
{
    if (dismissed)
        return;

    const auto pt = e.position;

    if (btnCancel.contains(pt) || !modalBounds.contains(pt))
    {
        dismissed = true;
        setVisible(false);
        setInterceptsMouseClicks(false, false);
        auto cb = std::move(onCancel);
        onConfirm = nullptr;
        if (cb)
            cb();
        return;
    }

    if (btnConfirm.contains(pt))
    {
        dismissed = true;
        setVisible(false);
        setInterceptsMouseClicks(false, false);
        auto cb = std::move(onConfirm);
        auto planCopy = std::move(plan);
        const bool rep = replaceExisting;
        onCancel = nullptr;
        if (cb)
            cb(planCopy, rep);
        return;
    }

    if (btnModeToggle.contains(pt))
    {
        replaceExisting = !replaceExisting;
        repaint();
        return;
    }

    for (const auto &pb : patternBtnHits)
    {
        if (pb.bounds.contains(pt))
        {
            SmartFolderImporter::reparsePlan(plan, pb.pattern);
            micScrollY = 0.0f;
            pieceScrollY = 0.0f;
            repaint();
            return;
        }
    }

    for (const auto &mr : micRowHits)
    {
        if (mr.micIdx < 0 || mr.micIdx >= static_cast<int>(plan.mics.size()))
            continue;
        auto &m = plan.mics[static_cast<size_t>(mr.micIdx)];
        if (mr.checkBounds.contains(pt))
        {
            m.included = !m.included;
            repaint();
            return;
        }
        if (mr.stereoBounds.contains(pt))
        {
            m.stereo = !m.stereo;
            repaint();
            return;
        }
        if (mr.scopeBounds.contains(pt))
        {
            if (m.scope == "shared")
            {
                m.scope = "piece";
                if (m.ownerPieceId.empty())
                {
                    if (!m.seenOnPieces.empty())
                        m.ownerPieceId = m.seenOnPieces.front();
                    else if (!plan.pieces.empty())
                        m.ownerPieceId = plan.pieces.front().id;
                }
            }
            else
            {
                m.scope = "shared";
                m.ownerPieceId.clear();
            }
            repaint();
            return;
        }
    }

    for (const auto &pr : pieceRowHits)
    {
        if (pr.checkBounds.contains(pt))
        {
            if (pr.pieceIdx >= 0 && pr.pieceIdx < static_cast<int>(plan.pieces.size()))
            {
                if (pr.zoneIdx < 0)
                    plan.pieces[static_cast<size_t>(pr.pieceIdx)].included =
                        !plan.pieces[static_cast<size_t>(pr.pieceIdx)].included;
                else if (pr.zoneIdx < static_cast<int>(plan.pieces[static_cast<size_t>(pr.pieceIdx)].zones.size()))
                    plan.pieces[static_cast<size_t>(pr.pieceIdx)].zones[static_cast<size_t>(pr.zoneIdx)].included =
                        !plan.pieces[static_cast<size_t>(pr.pieceIdx)].zones[static_cast<size_t>(pr.zoneIdx)].included;
                repaint();
                return;
            }
        }
    }
}

void SmartImportOverlay::mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &wheel)
{
    if (micsPaneBounds.contains(e.position))
    {
        micScrollY -= wheel.deltaY * 60.0f;
        repaint();
    }
    else if (piecesPaneBounds.contains(e.position))
    {
        pieceScrollY -= wheel.deltaY * 60.0f;
        repaint();
    }
}

} // namespace glorp
