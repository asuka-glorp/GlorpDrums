/*
    GlorpKitEditorWindow.cpp - GlorpKit Studio v3.0 standalone drumkit architect.
    Clean Minimal Dark/Light 4-tab workspace shell built for large multi-mic, multi-zone studio kits.
*/

#include "GlorpKitEditorWindow.h"
#include "GlorpDrumsAssets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace glorp
{

namespace
{

juce::Colour parseHexColourSafe(const std::string &hex, juce::Colour fallback = juce::Colour(0xffff8200))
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

std::string toHexColourString(juce::Colour c)
{
    char buf[16];
    std::snprintf(
        buf, sizeof(buf), "#%02x%02x%02x", (unsigned) c.getRed(), (unsigned) c.getGreen(), (unsigned) c.getBlue());
    return buf;
}

std::string normalizeSpriteKey(const std::string &g)
{
    juce::String s = juce::String::fromUTF8(g.c_str()).toLowerCase().trim();
    if (s.endsWith(".png"))
        s = s.dropLastCharacters(4);
    if (s.contains("kick"))
        return "kick";
    if (s.contains("snare"))
        return "snare";
    if (s.contains("hihat") || s.contains("hat"))
        return "hihat";
    if (s.contains("tom_1") || s.contains("tom1"))
        return "tom_1";
    if (s.contains("tom_2") || s.contains("tom2"))
        return "tom_2";
    if (s.contains("f_tom") || s.contains("floor") || s.contains("ftom"))
        return "f_tom";
    if (s.contains("crash_1") || s.contains("crash1"))
        return "crash_1";
    if (s.contains("crash_2") || s.contains("crash2"))
        return "crash_2";
    if (s.contains("ride"))
        return "ride";
    return s.toStdString();
}

juce::Image makeGlowSprite(const juce::Image &src, juce::Colour glowCol)
{
    if (!src.isValid())
        return {};
    const int w = src.getWidth();
    const int h = src.getHeight();
    juce::Image mask(juce::Image::ARGB, w, h, true);
    {
        juce::Image::BitmapData sData(src, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData mData(mask, juce::Image::BitmapData::writeOnly);
        const juce::uint8 r = glowCol.getRed();
        const juce::uint8 g = glowCol.getGreen();
        const juce::uint8 b = glowCol.getBlue();
        for (int y = 0; y < h; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                const auto a = sData.getPixelColour(x, y).getAlpha();
                if (a > 12)
                    mData.setPixelColour(x, y, juce::Colour::fromRGBA(r, g, b, a));
            }
        }
    }
    juce::Image glow(juce::Image::ARGB, w, h, true);
    juce::Graphics gg(glow);
    const int offsets[8][2] = {{-8, 0}, {8, 0}, {0, -8}, {0, 8}, {-6, -6}, {6, -6}, {-6, 6}, {6, 6}};
    gg.setOpacity(0.28f);
    for (auto &o : offsets)
        gg.drawImageAt(mask, o[0], o[1]);
    gg.setOpacity(0.85f);
    gg.drawImageAt(mask, 0, 0);
    return glow;
}

juce::String shortMidiNote(int note)
{
    static const char *names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (note < 0 || note > 127)
        return "---";
    return juce::String(names[note % 12]) + juce::String((note / 12) - 1);
}

void drawPillButton(juce::Graphics &g,
                    juce::Rectangle<float> r,
                    const juce::String &label,
                    juce::Colour bg,
                    juce::Colour border,
                    juce::Colour textCol,
                    float fontSize = 11.5f,
                    float corner = 5.0f)
{
    g.setColour(bg);
    g.fillRoundedRectangle(r, corner);
    g.setColour(border);
    g.drawRoundedRectangle(r, corner, 1.0f);
    g.setColour(textCol);
    g.setFont(displayFont(fontSize));
    g.drawText(label, r.reduced(5.0f, 0.0f), juce::Justification::centred, true);
}

void drawCard(juce::Graphics &g, juce::Rectangle<float> r, const Theme &t, float corner = 8.0f)
{
    g.setColour(t.panel);
    g.fillRoundedRectangle(r, corner);
    g.setColour(t.panelEdge.withAlpha(0.75f));
    g.drawRoundedRectangle(r, corner, 1.0f);
}

} // namespace

//==============================================================================
GlorpKitEditorComponent::GlorpKitEditorComponent(bool enableAudioDevice)
{
    setMinimalStyleEnabled(true);
    setCleanStyleEnabled(true);
    theme = Theme::minimalDark();

    setSize(1340, 840);
    setWantsKeyboardFocus(true);

    sampler.setSampleRateAndBlock(48000.0, 512);
    sampler.setMultiOutMode(false);

    if (GlorpAssets::logo_svgSize > 0)
    {
        auto svgStr = juce::String::fromUTF8(GlorpAssets::logo_svg, GlorpAssets::logo_svgSize);
        if (auto xml = juce::XmlDocument::parse(svgStr))
            logoDrawable = juce::Drawable::createFromSVG(*xml);
    }

    loadBuiltinSprites();
    project.createNewBlankKit();
    hitGlowColour = parseHexColourSafe(project.hitGlowColor);

    // Modular MICS workspace
    MicsWorkspace::Callbacks micCb;
    micCb.onBeforeMutate = [this](const juce::String &desc) { pushUndoState(desc); };
    micCb.onMicsChanged = [this]()
    {
        reloadActiveZoneIntoEngine();
        repaint();
    };
    micCb.onToast = [this](const juce::String &msg) { showStatusToast(msg); };
    micCb.getSelectedPieceIndex = [this]() { return selectedPieceIdx; };
    micsWorkspace = std::make_unique<MicsWorkspace>(project, theme, std::move(micCb));
    addChildComponent(*micsWorkspace);

    // Modular EXPORT workspace
    ExportWorkspace::Callbacks expCb;
    expCb.onMetadataChanged = [this]() { repaint(); };
    expCb.onJumpToZone = [this](int pi, int zi)
    {
        selectPiece(pi, false);
        selectZone(zi, false);
        setActiveTab(StudioTab::samples);
    };
    expCb.onSaveProject = [this]() { promptSaveWorkspaceProject(); };
    expCb.onPickGlowColor = [this]() { showHitGlowColorMenu(); };
    expCb.onToast = [this](const juce::String &msg) { showStatusToast(msg); };
    expCb.onRelinkCompleted = [this]() { reloadActiveZoneIntoEngine(); };
    exportWorkspace = std::make_unique<ExportWorkspace>(project, theme, std::move(expCb));
    addChildComponent(*exportWorkspace);

    // Inline search & inspector editors
    auto setupEditor = [this](juce::TextEditor &ed, const juce::String &placeholder = {})
    {
        ed.setFont(uiFont(12.5f));
        if (placeholder.isNotEmpty())
            ed.setTextToShowWhenEmpty(placeholder, theme.inkSoft.withAlpha(0.6f));
        addChildComponent(ed);
    };
    setupEditor(pieceFilterEditor, "Filter pieces...");
    setupEditor(pieceNameEditor);
    setupEditor(pieceIdEditor);
    setupEditor(zoneNameEditor);

    pieceFilterEditor.onTextChange = [this]()
    {
        treeScrollY = 0.0f;
        repaint();
    };

    pieceNameEditor.onTextChange = [this]()
    {
        if (suppressEditorCallbacks)
            return;
        if (selectedPieceIdx >= 0 && selectedPieceIdx < static_cast<int>(project.pieces.size()))
        {
            project.pieces[static_cast<size_t>(selectedPieceIdx)].name = pieceNameEditor.getText().toStdString();
            repaint();
        }
    };
    pieceIdEditor.onTextChange = [this]()
    {
        if (suppressEditorCallbacks)
            return;
        if (selectedPieceIdx >= 0 && selectedPieceIdx < static_cast<int>(project.pieces.size()))
        {
            const std::string oldId = project.pieces[static_cast<size_t>(selectedPieceIdx)].id;
            const std::string newId = sanitizeId(pieceIdEditor.getText().toStdString());
            project.pieces[static_cast<size_t>(selectedPieceIdx)].id = newId;
            for (auto &m : project.mics)
                if (m.scope == "piece" && m.ownerPieceId == oldId)
                    m.ownerPieceId = newId;
            repaint();
        }
    };
    zoneNameEditor.onTextChange = [this]()
    {
        if (suppressEditorCallbacks)
            return;
        if (selectedPieceIdx >= 0 && selectedPieceIdx < static_cast<int>(project.pieces.size()))
        {
            auto &p = project.pieces[static_cast<size_t>(selectedPieceIdx)];
            if (selectedZoneIdx >= 0 && selectedZoneIdx < static_cast<int>(p.zones.size()))
            {
                p.zones[static_cast<size_t>(selectedZoneIdx)].name = zoneNameEditor.getText().toStdString();
                repaint();
            }
        }
    };

    setDarkTheme(true);
    reloadActiveZoneIntoEngine();
    selectPiece(project.pieces.empty() ? -1 : 0, false);
    setActiveTab(StudioTab::samples);

    if (enableAudioDevice)
    {
        auto err = deviceManager.initialiseWithDefaultDevices(0, 2);
        if (!err.isEmpty())
            deviceManager.initialise(0, 2, nullptr, true);
        deviceManager.addAudioCallback(this);
        if (auto *dev = deviceManager.getCurrentAudioDevice())
            sampler.setSampleRateAndBlock(dev->getCurrentSampleRate(), dev->getCurrentBufferSizeSamples());
        else
            sampler.setSampleRateAndBlock(44100.0, 512);

        auto midiInputs = juce::MidiInput::getAvailableDevices();
        for (const auto &m : midiInputs)
        {
            deviceManager.setMidiInputDeviceEnabled(m.identifier, true);
            deviceManager.addMidiInputDeviceCallback(m.identifier, this);
        }
        audioDeviceActive = true;
    }
    else
    {
        sampler.setSampleRateAndBlock(44100.0, 512);
    }

    loadFirstTimeTutorialPreference();
    startTimerHz(30);
}

GlorpKitEditorComponent::~GlorpKitEditorComponent()
{
    stopTimer();
    if (audioDeviceActive)
    {
        deviceManager.removeAudioCallback(this);
        auto midiInputs = juce::MidiInput::getAvailableDevices();
        for (const auto &m : midiInputs)
            deviceManager.removeMidiInputDeviceCallback(m.identifier, this);
    }
}

void GlorpKitEditorComponent::setActiveTab(StudioTab tab)
{
    activeTab = tab;
    if (tab == StudioTab::mics && micsWorkspace != nullptr)
        micsWorkspace->refresh();
    if (tab == StudioTab::exportKit && exportWorkspace != nullptr)
        exportWorkspace->syncFromProject();
    if (tab == StudioTab::stage && !engineHasFullKit)
        reloadProjectIntoEngine();
    updateChildVisibility();
    resized();
    repaint();
}

void GlorpKitEditorComponent::updateChildVisibility()
{
    pieceFilterEditor.setVisible(true);
    if (micsWorkspace != nullptr)
        micsWorkspace->setVisible(activeTab == StudioTab::mics);
    if (exportWorkspace != nullptr)
        exportWorkspace->setVisible(activeTab == StudioTab::exportKit);

    const bool hasPiece = (selectedPieceIdx >= 0 && selectedPieceIdx < static_cast<int>(project.pieces.size()));
    const bool hasZone =
        hasPiece
        && (selectedZoneIdx >= 0
            && selectedZoneIdx < static_cast<int>(project.pieces[static_cast<size_t>(selectedPieceIdx)].zones.size()));

    pieceNameEditor.setVisible(activeTab == StudioTab::stage && hasPiece);
    pieceIdEditor.setVisible(activeTab == StudioTab::stage && hasPiece);
    zoneNameEditor.setVisible(activeTab == StudioTab::samples && hasZone);
}

void GlorpKitEditorComponent::loadBuiltinSprites()
{
    struct Entry
    {
        const char *key;
        const char *data;
        int size;
    };
    const Entry entries[] = {
        {"kick", GlorpAssets::kick_png, GlorpAssets::kick_pngSize},
        {"snare", GlorpAssets::snare_png, GlorpAssets::snare_pngSize},
        {"hihat", GlorpAssets::hihat_png, GlorpAssets::hihat_pngSize},
        {"tom_1", GlorpAssets::tom_1_png, GlorpAssets::tom_1_pngSize},
        {"tom_2", GlorpAssets::tom_2_png, GlorpAssets::tom_2_pngSize},
        {"f_tom", GlorpAssets::f_tom_png, GlorpAssets::f_tom_pngSize},
        {"crash_1", GlorpAssets::crash_1_png, GlorpAssets::crash_1_pngSize},
        {"crash_2", GlorpAssets::crash_2_png, GlorpAssets::crash_2_pngSize},
        {"ride", GlorpAssets::ride_png, GlorpAssets::ride_pngSize},
    };
    for (const auto &e : entries)
    {
        auto img = juce::ImageFileFormat::loadFrom(e.data, static_cast<size_t>(e.size));
        builtinImages[e.key] = img;
        builtinImages[std::string(e.key) + ".png"] = img;
    }
}

void GlorpKitEditorComponent::rebuildPieceSprites()
{
    const auto &pieces = project.pieces;
    pieceSprites.resize(pieces.size());
    hitGlowColour = parseHexColourSafe(project.hitGlowColor, hitGlowColour);

    for (size_t i = 0; i < pieces.size(); ++i)
    {
        const auto &p = pieces[i];
        juce::Image img;
        if (!p.customPngBytes.empty())
            img = juce::ImageFileFormat::loadFrom(p.customPngBytes.data(), p.customPngBytes.size());

        if (!img.isValid())
        {
            const std::string key = normalizeSpriteKey(p.graphicId.empty() ? p.name : p.graphicId);
            auto it = builtinImages.find(key);
            if (it != builtinImages.end())
                img = it->second;
            else if (!builtinImages.empty())
                img = builtinImages["snare"];
        }

        pieceSprites[i].rawImage = img;
        pieceSprites[i].glowImage = makeGlowSprite(img, hitGlowColour);
    }
    computeCanvasPieceBounds();
}

void GlorpKitEditorComponent::computeCanvasPieceBounds()
{
    if (canvasViewportBounds.isEmpty())
        return;
    const auto &pieces = project.pieces;
    if (pieceSprites.size() != pieces.size())
        pieceSprites.resize(pieces.size());

    const float W = canvasViewportBounds.getWidth();
    const float H = canvasViewportBounds.getHeight();
    const float scale = std::min(W / 880.0f, H / 620.0f);
    const float cx = canvasViewportBounds.getX() + W * 0.50f;
    const float gy = canvasViewportBounds.getY() + H * 0.94f;

    for (size_t i = 0; i < pieces.size(); ++i)
    {
        const auto &p = pieces[i];
        auto &sp = pieceSprites[i];
        float aspect = 1.0f;
        if (sp.rawImage.isValid() && sp.rawImage.getWidth() > 0)
            aspect = static_cast<float>(sp.rawImage.getHeight()) / static_cast<float>(sp.rawImage.getWidth());

        const float drawW = std::max(36.0f, p.normW * scale);
        const float drawH = drawW * aspect;
        const float x = cx + p.normX * scale;
        const float y = gy + p.normY * scale;
        sp.canvasBounds = {x, y, drawW, drawH};
    }
}

void GlorpKitEditorComponent::syncAuditionOverridesToSampler()
{
    for (int m = 0; m < sampler.numMicStrips(); ++m)
    {
        const std::string mName = sampler.micStripName(m).toStdString();
        auto mp = sampler.getMicStripParams(m);
        auto it = auditionMicOverrides.find(mName);
        if (it != auditionMicOverrides.end())
        {
            mp.level = it->second.level;
            mp.mute = it->second.mute;
            mp.solo = it->second.solo;
            mp.phaseInvert = it->second.phaseInvert;
        }
        else if (m < static_cast<int>(project.mics.size()))
        {
            mp.level = project.mics[static_cast<size_t>(m)].defaultLevel;
            mp.pan = project.mics[static_cast<size_t>(m)].defaultPan;
            mp.phaseInvert = project.mics[static_cast<size_t>(m)].defaultPhaseInvert;
        }
        sampler.setMicStripParams(m, mp);
    }
}

void GlorpKitEditorComponent::reloadProjectIntoEngine()
{
    hitGlowColour = parseHexColourSafe(project.hitGlowColor, hitGlowColour);
    rebuildPieceSprites();
    auto runtimeKit = project.buildRuntimeDrumKit();
    juce::String loadErr;
    sampler.loadKit(std::move(runtimeKit), loadErr);
    engineHasFullKit = true;
    syncAuditionOverridesToSampler();
    rebuildSelectedHitWaveform();
    updateChildVisibility();
    if (micsWorkspace != nullptr && activeTab == StudioTab::mics)
        micsWorkspace->refresh();
    if (exportWorkspace != nullptr && activeTab == StudioTab::exportKit)
        exportWorkspace->syncFromProject();
    repaint();
}

void GlorpKitEditorComponent::reloadActiveZoneIntoEngine()
{
    hitGlowColour = parseHexColourSafe(project.hitGlowColor, hitGlowColour);
    if (pieceSprites.size() != project.pieces.size())
        rebuildPieceSprites();

    if (selectedPieceIdx >= 0 && selectedPieceIdx < static_cast<int>(project.pieces.size()))
    {
        auto zoneKit = project.buildSingleZoneRuntimeDrumKit(selectedPieceIdx, selectedZoneIdx);
        juce::String loadErr;
        sampler.loadKit(std::move(zoneKit), loadErr);
        engineHasFullKit = false;
        syncAuditionOverridesToSampler();
    }
    rebuildSelectedHitWaveform();
    updateChildVisibility();
    repaint();
}

bool GlorpKitEditorComponent::openKitFile(const juce::File &file)
{
    std::string err;
    bool ok = false;
    if (file.hasFileExtension(".glorpproj"))
        ok = project.loadProjectFile(file.getFullPathName().toStdString(), err);
    else if (file.hasFileExtension(".glorpkit"))
        ok = project.openGlorpKitArchive(file.getFullPathName().toStdString(), err);
    else if (file.hasFileExtension(".xml"))
        ok = project.importDrumGizmoXml(file.getFullPathName().toStdString(), err);

    if (!ok)
    {
        showStatusToast("Failed to open: " + juce::String(err));
        return false;
    }

    selectedPieceIdx = project.pieces.empty() ? -1 : 0;
    selectedZoneIdx = 0;
    selectedHitIdx = 0;
    activeMicFilter = "*";
    expandedPieces.clear();
    if (!project.pieces.empty())
        expandedPieces.insert(project.pieces.front().id);

    auditionMicOverrides.clear();
    rebuildPieceSprites();
    reloadActiveZoneIntoEngine();
    selectPiece(selectedPieceIdx, false);
    if (exportWorkspace != nullptr)
        exportWorkspace->syncFromProject();
    showStatusToast("Opened: " + juce::String(project.title) + " (" + file.getFileName() + ")");
    return true;
}

bool GlorpKitEditorComponent::saveGlorpKitFile(const juce::File &targetFile)
{
    if (project.title == "Untitled Kit" || project.title.empty())
        project.title = targetFile.getFileNameWithoutExtension().replaceCharacter('_', ' ').toStdString();

    std::string err;
    if (!project.exportToGlorpKit(targetFile.getFullPathName().toStdString(), err))
    {
        showStatusToast("Export failed: " + juce::String(err));
        return false;
    }
    showStatusToast("Saved v3.0 .glorpkit package: " + targetFile.getFileName());
    return true;
}

bool GlorpKitEditorComponent::saveWorkspaceProjectFile(const juce::File &targetFile)
{
    std::string err;
    if (!project.saveProjectFile(targetFile.getFullPathName().toStdString(), err))
    {
        showStatusToast("Project save failed: " + juce::String(err));
        return false;
    }
    project.projectFilePath = targetFile.getFullPathName().toStdString();
    showStatusToast("Saved workspace: " + targetFile.getFileName());
    if (exportWorkspace != nullptr)
        exportWorkspace->repaint();
    repaint();
    return true;
}

void GlorpKitEditorComponent::setDarkTheme(bool dark)
{
    setMinimalStyleEnabled(true);
    setCleanStyleEnabled(true);
    theme = dark ? Theme::minimalDark() : Theme::minimalLight();

    if (GlorpAssets::logo_svgSize > 0)
    {
        auto svgStr = juce::String::fromUTF8(GlorpAssets::logo_svg, GlorpAssets::logo_svgSize);
        if (auto xml = juce::XmlDocument::parse(svgStr))
        {
            logoDrawable = juce::Drawable::createFromSVG(*xml);
            if (logoDrawable != nullptr && theme.isDark)
                logoDrawable->replaceColour(juce::Colours::black, theme.ink);
        }
    }

    for (auto *ed : {&pieceFilterEditor, &pieceNameEditor, &pieceIdEditor, &zoneNameEditor})
    {
        ed->setColour(juce::TextEditor::textColourId, theme.ink);
        ed->setColour(juce::TextEditor::backgroundColourId, theme.trough);
        ed->setColour(juce::TextEditor::outlineColourId, theme.panelEdge);
        ed->setColour(juce::TextEditor::focusedOutlineColourId, theme.accent);
        ed->applyColourToAllText(theme.ink);
    }
    pieceFilterEditor.setTextToShowWhenEmpty("Filter pieces...", theme.inkSoft.withAlpha(0.6f));
    if (micsWorkspace != nullptr)
        micsWorkspace->setTheme(theme);
    if (exportWorkspace != nullptr)
        exportWorkspace->setTheme(theme);
    if (smartImportOverlay != nullptr)
        smartImportOverlay->setTheme(theme);
    repaint();
}

void GlorpKitEditorComponent::setHitGlowColourHex(const std::string &hexColor)
{
    project.hitGlowColor = hexColor;
    hitGlowColour = parseHexColourSafe(hexColor, hitGlowColour);
    rebuildPieceSprites();
    if (selectedPieceIdx >= 0 && selectedPieceIdx < static_cast<int>(pieceSprites.size()))
        pieceSprites[static_cast<size_t>(selectedPieceIdx)].flash = 1.0f;
    showStatusToast("Updated Hit Glow Color to " + juce::String(hexColor).toUpperCase());
    if (exportWorkspace != nullptr)
        exportWorkspace->repaint();
    repaint();
}

void GlorpKitEditorComponent::setTutorialVisible(bool visible, int step)
{
    tutorialActive = visible;
    tutorialStep = juce::jlimit(0, 4, step);
    if (!visible)
        saveFirstTimeTutorialPreference(true);
    repaint();
}

void GlorpKitEditorComponent::nextTutorialStep()
{
    if (tutorialStep < 4)
    {
        ++tutorialStep;
        repaint();
    }
    else
    {
        setTutorialVisible(false, 0);
        showStatusToast("Tour complete! Reopen anytime via '? Tour'.");
    }
}

void GlorpKitEditorComponent::prevTutorialStep()
{
    if (tutorialStep > 0)
    {
        --tutorialStep;
        repaint();
    }
}

void GlorpKitEditorComponent::loadFirstTimeTutorialPreference()
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("GlorpDrums");
    auto settingsFile = dir.getChildFile("kit_editor_settings.xml");
    if (settingsFile.existsAsFile())
    {
        if (auto xml = juce::XmlDocument::parse(settingsFile))
        {
            if (xml->getBoolAttribute("tutorialCompleted", false))
            {
                tutorialActive = false;
                return;
            }
        }
    }
    tutorialActive = false; // Keep Studio clean & ready on first open; user can click "? Tour" anytime
    tutorialStep = 0;
}

void GlorpKitEditorComponent::saveFirstTimeTutorialPreference(bool completed)
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("GlorpDrums");
    dir.createDirectory();
    auto settingsFile = dir.getChildFile("kit_editor_settings.xml");
    juce::XmlElement root("GlorpKitEditorSettings");
    root.setAttribute("tutorialCompleted", completed);
    root.writeTo(settingsFile);
}

void GlorpKitEditorComponent::selectPiece(int pieceIndex, bool audition)
{
    const auto &pieces = project.pieces;
    if (pieces.empty())
    {
        selectedPieceIdx = -1;
        updateChildVisibility();
        repaint();
        return;
    }
    selectedPieceIdx = juce::jlimit(0, static_cast<int>(pieces.size()) - 1, pieceIndex);
    selectedZoneIdx = 0;
    selectedHitIdx = 0;
    matrixScrollY = 0.0f;
    hitMicListScrollY = 0.0f;
    expandedPieces.insert(pieces[static_cast<size_t>(selectedPieceIdx)].id);

    // Default target import mic to first relevant mic of this piece
    const auto relMics = project.getRelevantMicIndicesForPiece(selectedPieceIdx);
    if (!relMics.empty())
        targetImportMic = project.mics[static_cast<size_t>(relMics.front())].name;
    activeMicFilter = "*";

    updateInspectorEditors();
    updateChildVisibility();

    if (activeTab == StudioTab::samples)
        reloadActiveZoneIntoEngine();
    else
        rebuildSelectedHitWaveform();

    if (audition)
        triggerAuditionForPiece(selectedPieceIdx);
    repaint();
}

void GlorpKitEditorComponent::selectZone(int zoneIndex, bool audition)
{
    const auto &pieces = project.pieces;
    if (selectedPieceIdx < 0 || selectedPieceIdx >= static_cast<int>(pieces.size()))
        return;
    const auto &zones = pieces[static_cast<size_t>(selectedPieceIdx)].zones;
    if (zones.empty())
        return;

    selectedZoneIdx = juce::jlimit(0, static_cast<int>(zones.size()) - 1, zoneIndex);
    selectedHitIdx = 0;
    matrixScrollY = 0.0f;
    hitMicListScrollY = 0.0f;

    if (maxZoneScrollX > 0.0f && zoneTabBarBounds.getWidth() > 10.0f)
    {
        float zx = 0.0f;
        for (int z = 0; z < selectedZoneIdx; ++z)
        {
            juce::String lbl = juce::String(zones[static_cast<size_t>(z)].name) + " ("
                               + shortMidiNote(zones[static_cast<size_t>(z)].note) + ")";
            zx += std::max(96.0f, static_cast<float>(lbl.length()) * 7.2f + 18.0f) + 6.0f;
        }
        juce::String curLbl = juce::String(zones[static_cast<size_t>(selectedZoneIdx)].name) + " ("
                              + shortMidiNote(zones[static_cast<size_t>(selectedZoneIdx)].note) + ")";
        const float curTw = std::max(96.0f, static_cast<float>(curLbl.length()) * 7.2f + 18.0f);
        if (zx < zoneScrollX)
            zoneScrollX = zx;
        else if (zx + curTw > zoneScrollX + zoneTabBarBounds.getWidth())
            zoneScrollX = zx + curTw - zoneTabBarBounds.getWidth() + 8.0f;
        zoneScrollX = juce::jlimit(0.0f, maxZoneScrollX, zoneScrollX);
    }

    updateInspectorEditors();
    if (activeTab == StudioTab::samples)
        reloadActiveZoneIntoEngine();
    else
        rebuildSelectedHitWaveform();

    if (audition)
        triggerAuditionForZone(selectedPieceIdx, selectedZoneIdx);
    repaint();
}

void GlorpKitEditorComponent::selectHit(int hitIndex, bool audition)
{
    const auto &pieces = project.pieces;
    if (selectedPieceIdx < 0 || selectedPieceIdx >= static_cast<int>(pieces.size()))
        return;
    const auto &zones = pieces[static_cast<size_t>(selectedPieceIdx)].zones;
    if (selectedZoneIdx < 0 || selectedZoneIdx >= static_cast<int>(zones.size()))
        return;
    const auto &hits = zones[static_cast<size_t>(selectedZoneIdx)].hits;
    if (hits.empty())
    {
        selectedHitIdx = -1;
        rebuildSelectedHitWaveform();
        repaint();
        return;
    }
    selectedHitIdx = juce::jlimit(0, static_cast<int>(hits.size()) - 1, hitIndex);
    hitMicListScrollY = 0.0f;
    rebuildSelectedHitWaveform();
    if (audition)
        triggerAuditionForZone(selectedPieceIdx, selectedZoneIdx);
    repaint();
}

void GlorpKitEditorComponent::updateInspectorEditors()
{
    suppressEditorCallbacks = true;
    if (selectedPieceIdx >= 0 && selectedPieceIdx < static_cast<int>(project.pieces.size()))
    {
        const auto &p = project.pieces[static_cast<size_t>(selectedPieceIdx)];
        pieceNameEditor.setText(p.name, juce::dontSendNotification);
        pieceIdEditor.setText(p.id, juce::dontSendNotification);
        if (selectedZoneIdx >= 0 && selectedZoneIdx < static_cast<int>(p.zones.size()))
            zoneNameEditor.setText(p.zones[static_cast<size_t>(selectedZoneIdx)].name, juce::dontSendNotification);
    }
    suppressEditorCallbacks = false;
}

void GlorpKitEditorComponent::rebuildSelectedHitWaveform()
{
    selectedHitWaveform.assign(64, 0.0f);
    const auto &pieces = project.pieces;
    if (selectedPieceIdx < 0 || selectedPieceIdx >= static_cast<int>(pieces.size()))
        return;
    const auto &zones = pieces[static_cast<size_t>(selectedPieceIdx)].zones;
    if (selectedZoneIdx < 0 || selectedZoneIdx >= static_cast<int>(zones.size()))
        return;
    const auto &hits = zones[static_cast<size_t>(selectedZoneIdx)].hits;

    float power = 0.65f;
    std::string pathToRead;
    if (selectedHitIdx >= 0 && selectedHitIdx < static_cast<int>(hits.size()))
    {
        const auto &h = hits[static_cast<size_t>(selectedHitIdx)];
        power = juce::jlimit(0.15f, 1.0f, h.power);
        const EditableMicSample *ms = nullptr;
        if (activeMicFilter != "*")
            ms = h.findMicSample(activeMicFilter);
        if (ms == nullptr && !waveformPreviewMic.empty())
            ms = h.findMicSample(waveformPreviewMic);
        if (ms == nullptr && !h.micSamples.empty())
            ms = &h.micSamples.front();
        if (ms != nullptr)
            pathToRead = ms->sourceDiskPath;
    }

    if (!pathToRead.empty() && juce::File(pathToRead).existsAsFile())
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        if (std::unique_ptr<juce::AudioFormatReader> r {fm.createReaderFor(juce::File(pathToRead))})
        {
            const int total = static_cast<int>(std::min<juce::int64>(r->lengthInSamples, 48000));
            if (total > 64)
            {
                juce::AudioBuffer<float> buf(1, total);
                r->read(&buf, 0, total, 0, true, false);
                const float *d = buf.getReadPointer(0);
                const int step = std::max(1, total / 64);
                for (int i = 0; i < 64; ++i)
                {
                    float pk = 0.0f;
                    for (int j = 0; j < step && (i * step + j) < total; ++j)
                        pk = std::max(pk, std::abs(d[i * step + j]));
                    selectedHitWaveform[static_cast<size_t>(i)] = juce::jlimit(0.04f, 1.0f, pk);
                }
                return;
            }
        }
    }

    for (int i = 0; i < 64; ++i)
    {
        const float t = static_cast<float>(i) / 63.0f;
        const float env = std::exp(-t * 4.8f) * power;
        const float mod = 0.55f + 0.45f * std::abs(std::sin(static_cast<float>(i * 1.9 + selectedHitIdx * 0.7)));
        selectedHitWaveform[static_cast<size_t>(i)] = juce::jlimit(0.04f, 1.0f, env * mod);
    }
}

void GlorpKitEditorComponent::triggerAuditionForPiece(int pieceIdx)
{
    if (pieceIdx < 0 || pieceIdx >= static_cast<int>(project.pieces.size()))
        return;
    if (pieceIdx < static_cast<int>(pieceSprites.size()))
        pieceSprites[static_cast<size_t>(pieceIdx)].flash = 1.0f;
    triggerAuditionForZone(pieceIdx, 0);
}

void GlorpKitEditorComponent::triggerAuditionForZone(int pieceIdx, int zoneIdx)
{
    if (pieceIdx < 0 || pieceIdx >= static_cast<int>(project.pieces.size()))
        return;
    if (pieceIdx < static_cast<int>(pieceSprites.size()))
        pieceSprites[static_cast<size_t>(pieceIdx)].flash = 1.0f;

    const auto &p = project.pieces[static_cast<size_t>(pieceIdx)];
    if (zoneIdx < 0 || zoneIdx >= static_cast<int>(p.zones.size()))
    {
        startAuditionSynth(pieceIdx, 0.85f);
        return;
    }

    const auto &z = p.zones[static_cast<size_t>(zoneIdx)];
    float targetVel = 0.85f;
    if (selectedPieceIdx == pieceIdx && selectedZoneIdx == zoneIdx && selectedHitIdx >= 0
        && selectedHitIdx < static_cast<int>(z.hits.size()))
    {
        targetVel = std::clamp(z.hits[static_cast<size_t>(selectedHitIdx)].power, 0.08f, 1.0f);
    }

    bool hasPlayable = false;
    for (const auto &h : z.hits)
        for (const auto &ms : h.micSamples)
            if (!ms.sourceDiskPath.empty() || (!ms.sourceArchivePath.empty() && ms.archiveOffset >= 0))
                hasPlayable = true;

    if (!hasPlayable)
    {
        startAuditionSynth(pieceIdx, targetVel);
        repaint();
        return;
    }

    if (!engineHasFullKit)
    {
        if (pieceIdx != selectedPieceIdx || zoneIdx != selectedZoneIdx)
        {
            auto zoneKit = project.buildSingleZoneRuntimeDrumKit(pieceIdx, zoneIdx);
            juce::String err;
            sampler.loadKit(std::move(zoneKit), err);
            syncAuditionOverridesToSampler();
        }
        if (sampler.numInstruments() > 0)
            sampler.noteOn(0, targetVel, sampler.currentSamplePosition());
    }
    else
    {
        const int sIdx = project.getSamplerIndexForZone(pieceIdx, zoneIdx);
        if (sIdx >= 0 && sIdx < sampler.numInstruments())
            sampler.noteOn(sIdx, targetVel, sampler.currentSamplePosition());
    }

    repaint();
}

void GlorpKitEditorComponent::startAuditionSynth(int pieceIdx, float velocity)
{
    synthVoice.active = true;
    synthVoice.phase = 0.0f;
    synthVoice.env = std::clamp(velocity, 0.2f, 1.0f);
    std::string id = (pieceIdx >= 0 && pieceIdx < static_cast<int>(project.pieces.size()))
                         ? sanitizeId(project.pieces[static_cast<size_t>(pieceIdx)].id
                                      + project.pieces[static_cast<size_t>(pieceIdx)].name)
                         : "";
    if (id.find("kick") != std::string::npos)
    {
        synthVoice.freq = 115.0f;
        synthVoice.freqDecay = 0.996f;
        synthVoice.envDecay = 0.9994f;
        synthVoice.noiseMix = 0.08f;
    }
    else if (id.find("hat") != std::string::npos || id.find("crash") != std::string::npos
             || id.find("ride") != std::string::npos)
    {
        synthVoice.freq = 480.0f;
        synthVoice.freqDecay = 0.9999f;
        synthVoice.envDecay = 0.9995f;
        synthVoice.noiseMix = 0.88f;
    }
    else if (id.find("tom") != std::string::npos)
    {
        synthVoice.freq = 165.0f;
        synthVoice.freqDecay = 0.999f;
        synthVoice.envDecay = 0.9995f;
        synthVoice.noiseMix = 0.14f;
    }
    else
    {
        synthVoice.freq = 210.0f;
        synthVoice.freqDecay = 0.9985f;
        synthVoice.envDecay = 0.9992f;
        synthVoice.noiseMix = 0.48f;
    }
}

void GlorpKitEditorComponent::showStatusToast(const juce::String &text)
{
    statusBannerText = text;
    statusBannerAlpha = 1.0f;
    repaint();
}

//==============================================================================
// Undo / Redo
//==============================================================================
void GlorpKitEditorComponent::pushUndoState(const juce::String &actionDescription)
{
    HistorySnapshot snap;
    snap.project = project;
    snap.selectedPieceIdx = selectedPieceIdx;
    snap.selectedZoneIdx = selectedZoneIdx;
    snap.actionDescription = actionDescription;
    undoStack.push_back(std::move(snap));
    if (undoStack.size() > 40)
        undoStack.erase(undoStack.begin());
    redoStack.clear();
}

void GlorpKitEditorComponent::undo()
{
    if (undoStack.empty())
        return;
    HistorySnapshot cur;
    cur.project = project;
    cur.selectedPieceIdx = selectedPieceIdx;
    cur.selectedZoneIdx = selectedZoneIdx;
    cur.actionDescription = undoStack.back().actionDescription;
    redoStack.push_back(std::move(cur));

    auto prev = std::move(undoStack.back());
    undoStack.pop_back();
    project = std::move(prev.project);
    selectedPieceIdx = prev.selectedPieceIdx;
    selectedZoneIdx = prev.selectedZoneIdx;
    rebuildPieceSprites();
    reloadActiveZoneIntoEngine();
    updateInspectorEditors();
    showStatusToast("Undid: " + prev.actionDescription);
}

void GlorpKitEditorComponent::redo()
{
    if (redoStack.empty())
        return;
    HistorySnapshot cur;
    cur.project = project;
    cur.selectedPieceIdx = selectedPieceIdx;
    cur.selectedZoneIdx = selectedZoneIdx;
    cur.actionDescription = redoStack.back().actionDescription;
    undoStack.push_back(std::move(cur));

    auto nxt = std::move(redoStack.back());
    redoStack.pop_back();
    project = std::move(nxt.project);
    selectedPieceIdx = nxt.selectedPieceIdx;
    selectedZoneIdx = nxt.selectedZoneIdx;
    rebuildPieceSprites();
    reloadActiveZoneIntoEngine();
    updateInspectorEditors();
    showStatusToast("Redid: " + nxt.actionDescription);
}

//==============================================================================
// Layout
//==============================================================================
void GlorpKitEditorComponent::resized()
{
    auto full = getLocalBounds().toFloat();
    headerBounds = full.removeFromTop(54.0f);
    // Reserve clean 24px bottom status bar so status messages never overlap controls
    full.removeFromBottom(24.0f);

    // Tabs placed cleanly right after the logo/brand block with generous gap before right action buttons
    const float tabW = 84.0f;
    const float tabH = 30.0f;
    const float tabGap = 5.0f;
    const float tabStartX = 248.0f;
    const float tabY = headerBounds.getY() + 12.0f;
    tabMicsBounds = {tabStartX, tabY, tabW, tabH};
    tabSamplesBounds = {tabMicsBounds.getRight() + tabGap, tabY, tabW, tabH};
    tabStageBounds = {tabSamplesBounds.getRight() + tabGap, tabY, tabW, tabH};
    tabExportBounds = {tabStageBounds.getRight() + tabGap, tabY, tabW, tabH};

    // Right-aligned action buttons in header
    float rx = headerBounds.getRight() - 12.0f;
    const float by = headerBounds.getY() + 12.0f;
    const float bh = 30.0f;
    auto placeRight = [&](juce::Rectangle<float> &r, float w)
    {
        r = {rx - w, by, w, bh};
        rx = r.getX() - 5.0f;
    };
    placeRight(btnThemeToggle, 54.0f);
    placeRight(btnAudioSettings, 52.0f);
    placeRight(btnRedo, 44.0f);
    placeRight(btnUndo, 44.0f);
    placeRight(btnBuildKit, 102.0f);
    placeRight(btnSaveProj, 56.0f);
    placeRight(btnSmartImport, 108.0f);
    placeRight(btnOpenKit, 52.0f);
    placeRight(btnNewKit, 44.0f);
    btnTour = {};

    // Body: Left Persistent Kit Tree + Main Workspace Area
    auto body = full.reduced(10.0f, 8.0f);
    leftPanelBounds = body.removeFromLeft(248.0f);
    body.removeFromLeft(10.0f);
    mainAreaBounds = body;

    // Left panel controls
    const float lpad = 10.0f;
    pieceFilterEditor.setBounds(juce::Rectangle<float>(leftPanelBounds.getX() + lpad,
                                                       leftPanelBounds.getY() + 34.0f,
                                                       leftPanelBounds.getWidth() - 2.0f * lpad,
                                                       26.0f)
                                    .toNearestInt());
    const float btnY = leftPanelBounds.getY() + 66.0f;
    const float bw = (leftPanelBounds.getWidth() - 2.0f * lpad - 12.0f) / 3.0f;
    btnAddPiece = {leftPanelBounds.getX() + lpad, btnY, bw, 25.0f};
    btnDupPiece = {btnAddPiece.getRight() + 6.0f, btnY, bw, 25.0f};
    btnDelPiece = {btnDupPiece.getRight() + 6.0f, btnY, bw, 25.0f};
    treeViewportBounds = {leftPanelBounds.getX() + 6.0f,
                          btnY + 32.0f,
                          leftPanelBounds.getWidth() - 12.0f,
                          std::max(80.0f, leftPanelBounds.getBottom() - (btnY + 38.0f))};

    // Child workspaces
    if (micsWorkspace != nullptr)
        micsWorkspace->setBounds(mainAreaBounds.toNearestInt());
    if (exportWorkspace != nullptr)
        exportWorkspace->setBounds(mainAreaBounds.toNearestInt());

    // SAMPLES Workspace layout
    {
        auto sArea = mainAreaBounds;
        samplesRightBounds = sArea.removeFromRight(296.0f);
        sArea.removeFromRight(10.0f);
        samplesMainBounds = sArea;

        auto col = samplesMainBounds;
        zoneHeaderBounds = col.removeFromTop(68.0f);
        col.removeFromTop(8.0f);
        micStripBounds = col.removeFromTop(54.0f);
        col.removeFromTop(8.0f);
        miniMixerBounds = col.removeFromBottom(128.0f);
        col.removeFromBottom(8.0f);
        matrixAreaBounds = col;

        // Right inspector in SAMPLES tab
        auto rCol = samplesRightBounds;
        zoneNotesCardBounds = rCol.removeFromTop(214.0f);
        rCol.removeFromTop(10.0f);
        hitInspectorCardBounds = rCol;

        if (activeTab == StudioTab::samples)
        {
            zoneNameEditor.setBounds(juce::Rectangle<float>(zoneNotesCardBounds.getX() + 86.0f,
                                                            zoneNotesCardBounds.getY() + 34.0f,
                                                            zoneNotesCardBounds.getWidth() - 98.0f,
                                                            24.0f)
                                         .toNearestInt());
        }
    }

    // STAGE Workspace layout (always compute canvasViewportBounds so tests & drag hooks stay valid!)
    {
        auto stArea = mainAreaBounds;
        stageInspectorBounds = stArea.removeFromRight(288.0f);
        stArea.removeFromRight(10.0f);
        canvasPanelBounds = stArea;
        canvasViewportBounds = canvasPanelBounds.reduced(12.0f, 40.0f).withTrimmedBottom(6.0f);
        computeCanvasPieceBounds();

        if (activeTab == StudioTab::stage)
        {
            pieceNameEditor.setBounds(juce::Rectangle<float>(stageInspectorBounds.getX() + 92.0f,
                                                             stageInspectorBounds.getY() + 42.0f,
                                                             stageInspectorBounds.getWidth() - 104.0f,
                                                             24.0f)
                                          .toNearestInt());
            pieceIdEditor.setBounds(juce::Rectangle<float>(stageInspectorBounds.getX() + 92.0f,
                                                           stageInspectorBounds.getY() + 72.0f,
                                                           stageInspectorBounds.getWidth() - 104.0f,
                                                           24.0f)
                                        .toNearestInt());
        }
    }

    if (oraOverlay != nullptr)
        oraOverlay->setBounds(getLocalBounds());
    if (smartImportOverlay != nullptr)
        smartImportOverlay->setBounds(getLocalBounds());
}

//==============================================================================
// Painting
//==============================================================================
void GlorpKitEditorComponent::paint(juce::Graphics &g)
{
    g.fillAll(theme.background);

    paintHeader(g);
    paintLeftKitTree(g);

    if (activeTab == StudioTab::samples)
        paintSamplesWorkspace(g);
    else if (activeTab == StudioTab::stage)
        paintStageWorkspace(g);

    // Clean bottom status bar (never overlaps Mini-Mixer or workspace controls)
    {
        juce::Rectangle<float> statusBar {
            0.0f, static_cast<float>(getHeight()) - 24.0f, static_cast<float>(getWidth()), 24.0f};
        g.setColour(theme.panel);
        g.fillRect(statusBar);
        g.setColour(theme.panelEdge.withAlpha(0.6f));
        g.drawHorizontalLine(static_cast<int>(statusBar.getY()), 0.0f, statusBar.getRight());
        g.setColour(statusBannerAlpha > 0.1f ? theme.ink : theme.inkSoft);
        g.setFont(uiFont(11.0f));
        g.drawText(statusBannerText.isNotEmpty() ? statusBannerText : "Ready",
                   statusBar.reduced(12.0f, 0.0f),
                   juce::Justification::centredLeft,
                   true);
        g.setColour(theme.inkSoft);
        g.drawText(juce::String(project.pieces.size()) + " pieces | " + juce::String(project.mics.size()) + " mics | "
                       + juce::String(project.sampleRate) + " Hz",
                   statusBar.reduced(12.0f, 0.0f),
                   juce::Justification::centredRight,
                   true);
    }

    if (tutorialActive)
        paintGuidedTutorialOverlay(g);
}

void GlorpKitEditorComponent::paintHeader(juce::Graphics &g)
{
    g.setColour(theme.panel);
    g.fillRect(headerBounds);
    g.setColour(theme.panelEdge.withAlpha(0.7f));
    g.drawHorizontalLine(static_cast<int>(headerBounds.getBottom()) - 1, headerBounds.getX(), headerBounds.getRight());

    // Official GlorpDrums SVG Logo + Studio Brand
    float lx = 14.0f;
    if (logoDrawable != nullptr)
    {
        juce::Rectangle<float> logoRect {lx, headerBounds.getY() + 7.0f, 40.0f, 40.0f};
        logoDrawable->drawWithin(g, logoRect, juce::RectanglePlacement::centred, 1.0f);
        lx = logoRect.getRight() + 10.0f;
    }

    g.setColour(theme.ink);
    g.setFont(displayFont(16.0f));
    g.drawText(
        "GLORPKIT STUDIO", lx, headerBounds.getY() + 9.0f, 170.0f, 19.0f, juce::Justification::centredLeft, false);
    g.setColour(theme.inkSoft);
    g.setFont(uiFont(10.5f));
    g.drawText(juce::String(project.title).toUpperCase(),
               lx,
               headerBounds.getY() + 29.0f,
               std::max(110.0f, tabMicsBounds.getX() - lx - 12.0f),
               15.0f,
               juce::Justification::centredLeft,
               true);

    // 4 Workspace Tabs
    auto drawTab = [&](juce::Rectangle<float> r, const juce::String &label, StudioTab t)
    {
        const bool isAct = (activeTab == t);
        drawPillButton(g,
                       r,
                       label,
                       isAct ? theme.accent : theme.trough,
                       isAct ? theme.accent : theme.panelEdge.withAlpha(0.7f),
                       isAct ? juce::Colours::white : theme.inkSoft,
                       11.5f,
                       6.0f);
    };
    drawTab(tabMicsBounds, "MICS", StudioTab::mics);
    drawTab(tabSamplesBounds, "SAMPLES", StudioTab::samples);
    drawTab(tabStageBounds, "STAGE", StudioTab::stage);
    drawTab(tabExportBounds, "EXPORT", StudioTab::exportKit);

    // Action Buttons
    drawPillButton(g, btnNewKit, "New", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 11.0f);
    drawPillButton(g, btnOpenKit, "Open", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 11.0f);
    drawPillButton(g, btnSmartImport, "Smart Import...", theme.accent.withAlpha(0.20f), theme.accent, theme.ink, 11.0f);
    drawPillButton(g, btnSaveProj, "Save", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 11.0f);
    drawPillButton(g, btnBuildKit, "Build .glorpkit", theme.accent, theme.accent, juce::Colours::white, 11.0f);

    drawPillButton(g,
                   btnUndo,
                   "Undo",
                   theme.trough,
                   theme.panelEdge.withAlpha(0.7f),
                   canUndo() ? theme.ink : theme.inkSoft.withAlpha(0.4f),
                   10.5f);
    drawPillButton(g,
                   btnRedo,
                   "Redo",
                   theme.trough,
                   theme.panelEdge.withAlpha(0.7f),
                   canRedo() ? theme.ink : theme.inkSoft.withAlpha(0.4f),
                   10.5f);
    drawPillButton(g, btnAudioSettings, "Audio", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 10.5f);
    drawPillButton(g,
                   btnThemeToggle,
                   theme.isDark ? "Light" : "Dark",
                   theme.trough,
                   theme.panelEdge.withAlpha(0.7f),
                   theme.ink,
                   10.5f);
}

void GlorpKitEditorComponent::paintLeftKitTree(juce::Graphics &g)
{
    drawCard(g, leftPanelBounds, theme);

    g.setColour(theme.ink);
    g.setFont(displayFont(12.0f));
    g.drawText("KIT PIECES & ZONES (" + juce::String(project.pieces.size()) + ")",
               leftPanelBounds.getX() + 12.0f,
               leftPanelBounds.getY() + 10.0f,
               leftPanelBounds.getWidth() - 24.0f,
               18.0f,
               juce::Justification::centredLeft,
               false);

    drawPillButton(g, btnAddPiece, "+ Piece", theme.accent, theme.accent, juce::Colours::white, 11.0f);
    drawPillButton(g, btnDupPiece, "Dup", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 11.0f);
    drawPillButton(
        g, btnDelPiece, "Del", theme.trough, theme.panelEdge.withAlpha(0.7f), juce::Colour(0xffef4444), 11.0f);

    const juce::String filterStr = pieceFilterEditor.getText().trim().toLowerCase();

    // Order by Z-order (top to back) when on Stage tab, or natural piece order on other tabs
    std::vector<int> order;
    order.reserve(project.pieces.size());
    for (size_t i = 0; i < project.pieces.size(); ++i)
    {
        if (filterStr.isNotEmpty() && !juce::String(project.pieces[i].name).toLowerCase().contains(filterStr)
            && !juce::String(project.pieces[i].id).toLowerCase().contains(filterStr))
            continue;
        order.push_back(static_cast<int>(i));
    }
    if (activeTab == StudioTab::stage)
    {
        std::stable_sort(
            order.begin(),
            order.end(),
            [&](int a, int b)
            { return project.pieces[static_cast<size_t>(a)].zOrder > project.pieces[static_cast<size_t>(b)].zOrder; });
    }

    // Measure total scrollable tree height
    const float pieceRowH = 40.0f;
    const float zoneRowH = 26.0f;
    treeContentH = 4.0f;
    for (int idx : order)
    {
        const auto &p = project.pieces[static_cast<size_t>(idx)];
        treeContentH += pieceRowH;
        if (expandedPieces.count(p.id) > 0)
            treeContentH += static_cast<float>(p.zones.size()) * zoneRowH + 4.0f;
    }

    treeScrollY = juce::jlimit(0.0f, std::max(0.0f, treeContentH - treeViewportBounds.getHeight()), treeScrollY);
    treeRowHits.clear();

    const bool hasScroll = (treeContentH > treeViewportBounds.getHeight());
    const float contentW = treeViewportBounds.getWidth() - (hasScroll ? 10.0f : 4.0f);

    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(treeViewportBounds.toNearestInt());

        float y = treeViewportBounds.getY() + 2.0f - treeScrollY;

        for (int idx : order)
        {
            const auto &p = project.pieces[static_cast<size_t>(idx)];
            const bool isSel = (idx == selectedPieceIdx);
            const bool isExp = (expandedPieces.count(p.id) > 0);

            juce::Rectangle<float> r {treeViewportBounds.getX() + 2.0f, y, contentW, pieceRowH - 4.0f};
            if (r.getBottom() >= treeViewportBounds.getY() && r.getY() <= treeViewportBounds.getBottom())
            {
                g.setColour(isSel ? theme.accent.withAlpha(0.18f) : theme.trough);
                g.fillRoundedRectangle(r, 6.0f);
                g.setColour(isSel ? theme.accent : theme.panelEdge.withAlpha(0.7f));
                g.drawRoundedRectangle(r, 6.0f, isSel ? 1.5f : 1.0f);

                TreeRowHit hit;
                hit.pieceIndex = idx;
                hit.zoneIndex = -1;
                hit.rowBounds = r;

                hit.expandBounds = {r.getX() + 4.0f, r.getY() + 7.0f, 20.0f, 22.0f};
                g.setColour(theme.inkSoft);
                g.setFont(displayFont(11.0f));
                g.drawText(isExp ? "v" : ">", hit.expandBounds, juce::Justification::centred, false);

                float rightX = r.getRight() - 4.0f;
                hit.hitBounds = {rightX - 28.0f, r.getY() + 7.0f, 28.0f, 22.0f};
                rightX = hit.hitBounds.getX() - 4.0f;
                drawPillButton(
                    g, hit.hitBounds, "Hit", theme.accent.withAlpha(0.24f), theme.accent, theme.ink, 9.5f, 4.0f);

                if (activeTab == StudioTab::stage)
                {
                    hit.downBounds = {rightX - 18.0f, r.getY() + 7.0f, 18.0f, 22.0f};
                    rightX = hit.downBounds.getX() - 2.0f;
                    hit.upBounds = {rightX - 18.0f, r.getY() + 7.0f, 18.0f, 22.0f};
                    rightX = hit.upBounds.getX() - 3.0f;
                    hit.visBounds = {rightX - 18.0f, r.getY() + 7.0f, 18.0f, 22.0f};
                    rightX = hit.visBounds.getX() - 4.0f;

                    drawPillButton(
                        g, hit.upBounds, "^", theme.panel, theme.panelEdge.withAlpha(0.7f), theme.ink, 10.0f, 3.0f);
                    drawPillButton(
                        g, hit.downBounds, "v", theme.panel, theme.panelEdge.withAlpha(0.7f), theme.ink, 10.0f, 3.0f);
                    drawPillButton(g,
                                   hit.visBounds,
                                   p.visible ? "V" : "-",
                                   p.visible ? juce::Colour(0xff2ecc71).withAlpha(0.24f) : theme.panel,
                                   theme.panelEdge.withAlpha(0.7f),
                                   theme.ink,
                                   9.5f,
                                   3.0f);
                }

                const float tx = hit.expandBounds.getRight() + 3.0f;
                const float tw = std::max(40.0f, rightX - tx);
                g.setColour(theme.ink);
                g.setFont(displayFont(12.5f));
                g.drawText(p.name, tx, r.getY() + 3.0f, tw, 17.0f, juce::Justification::centredLeft, true);

                int totalHits = 0;
                for (const auto &z : p.zones)
                    totalHits += static_cast<int>(z.hits.size());
                const int localMics = static_cast<int>(project.getPieceLocalMicIndices(p.id).size());

                g.setColour(theme.inkSoft);
                g.setFont(uiFont(10.0f));
                const juce::String sep = juce::String::fromUTF8(" \xc2\xb7 ");
                juce::String sub = juce::String(p.zones.size()) + "z" + sep + juce::String(totalHits) + " hits"
                                   + (localMics > 0 ? (sep + juce::String(localMics) + " close") : "");
                g.drawText(sub, tx, r.getY() + 19.0f, tw, 14.0f, juce::Justification::centredLeft, true);

                treeRowHits.push_back(hit);
            }
            y += pieceRowH;

            if (isExp)
            {
                for (size_t zi = 0; zi < p.zones.size(); ++zi)
                {
                    const auto &z = p.zones[zi];
                    const bool isZSel = (isSel && static_cast<int>(zi) == selectedZoneIdx);
                    juce::Rectangle<float> zr {treeViewportBounds.getX() + 20.0f, y, contentW - 18.0f, zoneRowH - 3.0f};
                    if (zr.getBottom() >= treeViewportBounds.getY() && zr.getY() <= treeViewportBounds.getBottom())
                    {
                        g.setColour(isZSel ? theme.accent.withAlpha(0.26f) : theme.panel);
                        g.fillRoundedRectangle(zr, 4.0f);
                        g.setColour(isZSel ? theme.accent : theme.panelEdge.withAlpha(0.7f).withAlpha(0.6f));
                        g.drawRoundedRectangle(zr, 4.0f, 1.0f);

                        g.setColour(isZSel ? theme.ink : theme.inkSoft);
                        g.setFont(uiFont(11.0f));
                        g.drawText(z.name,
                                   zr.getX() + 8.0f,
                                   zr.getY(),
                                   zr.getWidth() - 56.0f,
                                   zr.getHeight(),
                                   juce::Justification::centredLeft,
                                   true);

                        g.setColour(theme.inkSoft);
                        g.setFont(displayFont(9.5f));
                        g.drawText(shortMidiNote(z.note),
                                   zr.getRight() - 46.0f,
                                   zr.getY(),
                                   40.0f,
                                   zr.getHeight(),
                                   juce::Justification::centredRight,
                                   false);

                        TreeRowHit zhit;
                        zhit.pieceIndex = idx;
                        zhit.zoneIndex = static_cast<int>(zi);
                        zhit.rowBounds = zr;
                        treeRowHits.push_back(zhit);
                    }
                    y += zoneRowH;
                }
                y += 4.0f;
            }
        }
    }

    if (hasScroll)
    {
        const float sbW = 5.0f;
        juce::Rectangle<float> track {treeViewportBounds.getRight() - sbW - 1.0f,
                                      treeViewportBounds.getY() + 2.0f,
                                      sbW,
                                      treeViewportBounds.getHeight() - 4.0f};
        g.setColour(theme.trough);
        g.fillRoundedRectangle(track, 2.5f);
        const float frac = treeViewportBounds.getHeight() / treeContentH;
        const float th = std::max(24.0f, track.getHeight() * frac);
        const float maxS = std::max(1.0f, treeContentH - treeViewportBounds.getHeight());
        const float ty = track.getY() + (treeScrollY / maxS) * (track.getHeight() - th);
        g.setColour(theme.panelEdge);
        g.fillRoundedRectangle(track.getX(), ty, sbW, th, 2.5f);
    }
}

void GlorpKitEditorComponent::paintSamplesWorkspace(juce::Graphics &g)
{
    if (selectedPieceIdx < 0 || selectedPieceIdx >= static_cast<int>(project.pieces.size()))
    {
        drawCard(g, mainAreaBounds, theme);
        g.setColour(theme.ink);
        g.setFont(displayFont(20.0f));
        g.drawText("Welcome to GlorpKit Studio v3.0",
                   mainAreaBounds.withHeight(34.0f).withY(mainAreaBounds.getCentreY() - 68.0f),
                   juce::Justification::centred,
                   false);
        g.setColour(theme.inkSoft);
        g.setFont(uiFont(13.5f));
        g.drawText("Import an entire studio sample folder automatically, or create your first instrument piece:",
                   mainAreaBounds.withHeight(24.0f).withY(mainAreaBounds.getCentreY() - 32.0f),
                   juce::Justification::centred,
                   false);

        const float bw = 190.0f;
        const float gap = 14.0f;
        const float startX = mainAreaBounds.getCentreX() - (bw * 3.0f + gap * 2.0f) * 0.5f;
        const float by = mainAreaBounds.getCentreY() + 12.0f;
        btnBlankSmartImport = {startX, by, bw, 38.0f};
        btnBlankAddPiece = {btnBlankSmartImport.getRight() + gap, by, bw, 38.0f};
        btnBlankImportOra = {btnBlankAddPiece.getRight() + gap, by, bw, 38.0f};

        drawPillButton(
            g, btnBlankSmartImport, "Smart Import Folder...", theme.accent, theme.accent, juce::Colours::white, 12.5f);
        drawPillButton(g, btnBlankAddPiece, "+ Add First Piece", theme.trough, theme.panelEdge, theme.ink, 12.5f);
        drawPillButton(g, btnBlankImportOra, "Import .ORA Artwork...", theme.trough, theme.panelEdge, theme.ink, 12.5f);
        return;
    }

    const auto &piece = project.pieces[static_cast<size_t>(selectedPieceIdx)];
    if (selectedZoneIdx < 0 || selectedZoneIdx >= static_cast<int>(piece.zones.size()))
        return;
    const auto &zone = piece.zones[static_cast<size_t>(selectedZoneIdx)];

    // =========================================================================
    // 1. ZONE HEADER CARD (Top Row: Piece Title + Grid Steppers + Import; Bottom Row: Scrollable Zone Tabs)
    // =========================================================================
    drawCard(g, zoneHeaderBounds, theme);

    const float row1Y = zoneHeaderBounds.getY() + 7.0f;
    const float row1H = 24.0f;

    float rx = zoneHeaderBounds.getRight() - 10.0f;
    btnImportZoneWavs = {rx - 104.0f, row1Y, 104.0f, row1H};
    rx = btnImportZoneWavs.getX() - 6.0f;
    btnAutoPower = {rx - 84.0f, row1Y, 84.0f, row1H};
    rx = btnAutoPower.getX() - 8.0f;

    btnRrUp = {rx - 22.0f, row1Y, 22.0f, row1H};
    pillRrCount = {btnRrUp.getX() - 52.0f, row1Y, 50.0f, row1H};
    btnRrDown = {pillRrCount.getX() - 24.0f, row1Y, 22.0f, row1H};
    rx = btnRrDown.getX() - 8.0f;

    btnVelUp = {rx - 22.0f, row1Y, 22.0f, row1H};
    pillVelCount = {btnVelUp.getX() - 56.0f, row1Y, 54.0f, row1H};
    btnVelDown = {pillVelCount.getX() - 24.0f, row1Y, 22.0f, row1H};

    g.setColour(theme.ink);
    g.setFont(displayFont(14.0f));
    g.drawText(juce::String(piece.name).toUpperCase() + "  /  " + juce::String(zone.name).toUpperCase(),
               zoneHeaderBounds.getX() + 12.0f,
               row1Y,
               std::max(80.0f, btnVelDown.getX() - zoneHeaderBounds.getX() - 18.0f),
               row1H,
               juce::Justification::centredLeft,
               true);

    drawPillButton(g, btnVelDown, "-", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 12.0f, 4.0f);
    drawPillButton(g,
                   pillVelCount,
                   "Vel " + juce::String(zone.numVelocityLayers),
                   theme.background,
                   theme.panelEdge.withAlpha(0.7f),
                   theme.ink,
                   10.5f,
                   4.0f);
    drawPillButton(g, btnVelUp, "+", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 12.0f, 4.0f);

    drawPillButton(g, btnRrDown, "-", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 12.0f, 4.0f);
    drawPillButton(g,
                   pillRrCount,
                   "RR " + juce::String(zone.numRoundRobins),
                   theme.background,
                   theme.panelEdge.withAlpha(0.7f),
                   theme.ink,
                   10.5f,
                   4.0f);
    drawPillButton(g, btnRrUp, "+", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 12.0f, 4.0f);

    drawPillButton(g, btnAutoPower, "Auto Power", theme.trough, theme.panelEdge, theme.ink, 10.5f, 4.0f);
    drawPillButton(g, btnImportZoneWavs, "+ Load WAVs", theme.accent, theme.accent, juce::Colours::white, 10.5f, 4.0f);

    // Row 2: Scrollable Zone Tabs + "+ Zone" + "Del"
    const float row2Y = zoneHeaderBounds.getY() + 37.0f;
    const float row2H = 24.0f;
    btnDeleteZone = {zoneHeaderBounds.getRight() - 62.0f, row2Y, 52.0f, row2H};
    btnAddZone = {btnDeleteZone.getX() - 74.0f, row2Y, 68.0f, row2H};

    drawPillButton(g,
                   btnAddZone,
                   "+ Zone",
                   juce::Colour(0xff2ecc71).withAlpha(0.20f),
                   juce::Colour(0xff2ecc71),
                   theme.ink,
                   10.5f,
                   4.0f);
    drawPillButton(g,
                   btnDeleteZone,
                   "Del",
                   theme.trough,
                   theme.panelEdge.withAlpha(0.7f),
                   piece.zones.size() > 1 ? juce::Colour(0xffef4444) : theme.inkSoft.withAlpha(0.4f),
                   10.5f,
                   4.0f);

    zoneTabHits.clear();
    float totalTabsW = 0.0f;
    std::vector<float> tabWidths(piece.zones.size());
    for (size_t zi = 0; zi < piece.zones.size(); ++zi)
    {
        juce::String lbl = juce::String(piece.zones[zi].name) + " (" + shortMidiNote(piece.zones[zi].note) + ")";
        tabWidths[zi] = std::max(96.0f, static_cast<float>(lbl.length()) * 7.2f + 18.0f);
        totalTabsW += tabWidths[zi] + 6.0f;
    }

    const float tabLeft = zoneHeaderBounds.getX() + 12.0f;
    const float tabAvailW = btnAddZone.getX() - 8.0f - tabLeft;
    const bool needsZScroll = (totalTabsW > tabAvailW && tabAvailW > 60.0f);
    if (needsZScroll)
    {
        btnZoneScrollLeft = {tabLeft, row2Y, 20.0f, row2H};
        btnZoneScrollRight = {btnAddZone.getX() - 26.0f, row2Y, 20.0f, row2H};
        zoneTabBarBounds = {btnZoneScrollLeft.getRight() + 4.0f,
                            row2Y,
                            btnZoneScrollRight.getX() - (btnZoneScrollLeft.getRight() + 6.0f),
                            row2H};
        maxZoneScrollX = std::max(0.0f, totalTabsW - zoneTabBarBounds.getWidth());
    }
    else
    {
        btnZoneScrollLeft = {};
        btnZoneScrollRight = {};
        zoneTabBarBounds = {tabLeft, row2Y, std::max(10.0f, tabAvailW), row2H};
        maxZoneScrollX = 0.0f;
        zoneScrollX = 0.0f;
    }
    zoneScrollX = juce::jlimit(0.0f, maxZoneScrollX, zoneScrollX);

    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(zoneTabBarBounds.toNearestInt());
        float zx = zoneTabBarBounds.getX() - zoneScrollX;
        for (size_t zi = 0; zi < piece.zones.size(); ++zi)
        {
            const bool isZSel = (static_cast<int>(zi) == selectedZoneIdx);
            juce::String lbl = juce::String(piece.zones[zi].name) + " (" + shortMidiNote(piece.zones[zi].note) + ")";
            juce::Rectangle<float> tr {zx, row2Y, tabWidths[zi], row2H};
            drawPillButton(g,
                           tr,
                           lbl,
                           isZSel ? theme.accent : theme.trough,
                           isZSel ? theme.accent : theme.panelEdge.withAlpha(0.7f),
                           isZSel ? juce::Colours::white : theme.ink,
                           10.5f,
                           4.0f);
            zoneTabHits.push_back({static_cast<int>(zi), tr});
            zx += tabWidths[zi] + 6.0f;
        }
    }
    if (needsZScroll)
    {
        drawPillButton(
            g, btnZoneScrollLeft, "<", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 11.0f, 4.0f);
        drawPillButton(
            g, btnZoneScrollRight, ">", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 11.0f, 4.0f);
    }

    // =========================================================================
    // 2. SCOPED MULTI-MIC DROP STRIP (Only Close Mics for this piece + Shared Mics!)
    // =========================================================================
    drawCard(g, micStripBounds, theme);
    g.setColour(theme.inkSoft);
    g.setFont(displayFont(9.5f));
    g.drawText("ACTIVE MICS FOR THIS PIECE - CLICK TO FILTER, CLICK '+' OR DROP WAV FOLDER ONTO A MIC LANE",
               micStripBounds.getX() + 12.0f,
               micStripBounds.getY() + 4.0f,
               micStripBounds.getWidth() - 24.0f,
               14.0f,
               juce::Justification::centredLeft,
               true);

    micDropLaneHits.clear();
    const auto relevantMics = project.getRelevantMicIndicesForPiece(selectedPieceIdx);
    const int totalZoneHits = static_cast<int>(zone.hits.size());

    auto lanesClip = micStripBounds.withTrimmedTop(20.0f).reduced(10.0f, 4.0f);
    float totalLanesW = 86.0f;
    for (int mIdx : relevantMics)
    {
        const auto &m = project.mics[static_cast<size_t>(mIdx)];
        const juce::String lbl = m.title.empty() ? juce::String(m.name) : juce::String(m.title);
        totalLanesW += std::max(118.0f, static_cast<float>(lbl.length()) * 6.8f + 78.0f) + 6.0f;
    }
    micStripScrollX = juce::jlimit(0.0f, std::max(0.0f, totalLanesW - lanesClip.getWidth()), micStripScrollX);

    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(lanesClip.toNearestInt());

        float mx = lanesClip.getX() - micStripScrollX;
        const float my = lanesClip.getY();
        const float mh = lanesClip.getHeight();

        // "ALL MICS" pill
        juce::Rectangle<float> allR {mx, my, 78.0f, mh};
        const bool isAll = (activeMicFilter == "*");
        drawPillButton(g,
                       allR,
                       "ALL MICS",
                       isAll ? theme.accent : theme.trough,
                       isAll ? theme.accent : theme.panelEdge,
                       isAll ? juce::Colours::white : theme.ink,
                       10.0f,
                       5.0f);
        micDropLaneHits.push_back({"*", allR, {}});
        mx = allR.getRight() + 8.0f;

        for (int mIdx : relevantMics)
        {
            const auto &m = project.mics[static_cast<size_t>(mIdx)];
            const bool isPieceLocal = (m.scope == "piece" && !m.ownerPieceId.empty());
            const int cov = project.countZoneHitsWithMic(selectedPieceIdx, selectedZoneIdx, m.name);
            const bool isAct = (activeMicFilter == m.name);
            const juce::String lbl = m.title.empty() ? juce::String(m.name) : juce::String(m.title);
            const float lw = std::max(118.0f, static_cast<float>(lbl.length()) * 6.8f + 78.0f);

            juce::Rectangle<float> r {mx, my, lw, mh};
            const juce::Colour scopeDot = isPieceLocal ? juce::Colour(0xfff59e0b) : juce::Colour(0xff2ecc71);
            const juce::Colour covCol = (totalZoneHits > 0 && cov >= totalZoneHits)
                                            ? juce::Colour(0xff2ecc71)
                                            : (cov > 0 ? juce::Colour(0xfff59e0b) : theme.inkSoft);

            g.setColour(isAct ? theme.accent.withAlpha(0.22f) : theme.trough);
            g.fillRoundedRectangle(r, 5.0f);
            g.setColour(isAct ? theme.accent : theme.panelEdge.withAlpha(0.7f));
            g.drawRoundedRectangle(r, 5.0f, isAct ? 1.5f : 1.0f);

            // Scope dot
            g.setColour(scopeDot);
            g.fillEllipse(r.getX() + 6.0f, r.getCentreY() - 3.5f, 7.0f, 7.0f);

            // "+" import button on right
            juce::Rectangle<float> addR {r.getRight() - 22.0f, r.getY() + 3.0f, 19.0f, r.getHeight() - 6.0f};
            drawPillButton(g, addR, "+", theme.panel, theme.panelEdge, theme.ink, 11.5f, 3.0f);

            // Coverage badge
            juce::Rectangle<float> covR {addR.getX() - 40.0f, r.getY() + 4.0f, 36.0f, r.getHeight() - 8.0f};
            g.setColour(covCol.withAlpha(0.18f));
            g.fillRoundedRectangle(covR, 3.0f);
            g.setColour(covCol);
            g.setFont(displayFont(9.5f));
            g.drawText(
                juce::String(cov) + "/" + juce::String(totalZoneHits), covR, juce::Justification::centred, false);

            // Mic Title
            g.setColour(theme.ink);
            g.setFont(uiFont(11.0f));
            g.drawText(lbl + (m.stereo ? " [ST]" : ""),
                       r.getX() + 17.0f,
                       r.getY(),
                       covR.getX() - (r.getX() + 20.0f),
                       r.getHeight(),
                       juce::Justification::centredLeft,
                       true);

            micDropLaneHits.push_back({m.name, r, addR});
            mx += lw + 6.0f;
        }
    }

    // =========================================================================
    // 3. VELOCITY x ROUND-ROBIN MULTI-MIC MATRIX
    // =========================================================================
    drawCard(g, matrixAreaBounds, theme);
    matrixCellHits.clear();

    // Count how many distinct mics are used anywhere in this zone (for completeness badge)
    std::set<std::string> zoneActiveMics;
    for (const auto &h : zone.hits)
        for (const auto &ms : h.micSamples)
            zoneActiveMics.insert(ms.mic);
    const int expectedMics = std::max(1, static_cast<int>(zoneActiveMics.size()));

    const int numVelRows = juce::jlimit(1, 32, zone.numVelocityLayers);
    const int numRrCols = juce::jlimit(1, 16, zone.numRoundRobins);
    const float labelColW = 78.0f;
    const float colHdrH = 22.0f;
    const float sbW = 8.0f;

    auto gridArea = matrixAreaBounds.reduced(10.0f, 8.0f);
    const float naturalCellH = 28.0f;
    const float totalGridH = colHdrH + static_cast<float>(numVelRows) * naturalCellH;
    const bool needsScroll = (totalGridH > gridArea.getHeight());
    const float availW = gridArea.getWidth() - labelColW - (needsScroll ? sbW + 4.0f : 2.0f);
    const float cellW = availW / static_cast<float>(numRrCols);
    const float cellH =
        needsScroll ? naturalCellH
                    : std::clamp((gridArea.getHeight() - colHdrH) / static_cast<float>(numVelRows), 28.0f, 52.0f);

    matrixScrollY = needsScroll ? juce::jlimit(0.0f, totalGridH - gridArea.getHeight(), matrixScrollY) : 0.0f;

    for (int c = 0; c < numRrCols; ++c)
    {
        juce::Rectangle<float> ch {
            gridArea.getX() + labelColW + static_cast<float>(c) * cellW, gridArea.getY(), cellW - 4.0f, colHdrH};
        g.setColour(theme.inkSoft);
        g.setFont(displayFont(10.5f));
        g.drawText("RR" + juce::String(c + 1), ch, juce::Justification::centred, false);
    }

    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(gridArea.withTrimmedTop(colHdrH).toNearestInt());

        for (int r = 0; r < numVelRows; ++r)
        {
            const int velLayer = (numVelRows - 1) - r;
            const float cy = gridArea.getY() + colHdrH + static_cast<float>(r) * cellH - matrixScrollY;
            if (cy + cellH < gridArea.getY() + colHdrH || cy > gridArea.getBottom())
                continue;

            const float pwr = (numVelRows > 1)
                                  ? 0.12f + 0.88f * (static_cast<float>(velLayer) / static_cast<float>(numVelRows - 1))
                                  : 1.0f;
            char vbuf[24];
            std::snprintf(vbuf, sizeof(vbuf), "v%d (%.2f)", velLayer + 1, pwr);
            g.setColour(theme.inkSoft);
            g.setFont(displayFont(10.5f));
            g.drawText(
                vbuf, gridArea.getX(), cy, labelColW - 6.0f, cellH - 4.0f, juce::Justification::centredLeft, false);

            for (int c = 0; c < numRrCols; ++c)
            {
                juce::Rectangle<float> cellR {
                    gridArea.getX() + labelColW + static_cast<float>(c) * cellW, cy, cellW - 4.0f, cellH - 4.0f};
                int foundHit = -1;
                for (size_t hi = 0; hi < zone.hits.size(); ++hi)
                {
                    const int hv = juce::jlimit(0, numVelRows - 1, zone.hits[hi].velocityLayerIndex);
                    const int hr = juce::jlimit(0, numRrCols - 1, zone.hits[hi].roundRobinIndex);
                    if (hv == velLayer && hr == c)
                    {
                        foundHit = static_cast<int>(hi);
                        break;
                    }
                }

                const bool isSel = (foundHit >= 0 && foundHit == selectedHitIdx);
                const bool isDropTgt = (isDraggingMatrixHit && cellR.contains(dragMatrixMousePos));

                juce::Colour bg = theme.trough.withAlpha(0.55f);
                juce::Colour brd = theme.panelEdge.withAlpha(0.7f);
                if (isDropTgt)
                {
                    bg = theme.accent.withAlpha(0.35f);
                    brd = theme.accent;
                }
                else if (foundHit >= 0)
                {
                    const auto &h = zone.hits[static_cast<size_t>(foundHit)];
                    if (activeMicFilter != "*")
                    {
                        const bool hasFiltered = (h.findMicSample(activeMicFilter) != nullptr);
                        bg = isSel ? theme.accent.withAlpha(0.28f)
                                   : (hasFiltered ? juce::Colour(0xff2ecc71).withAlpha(0.16f)
                                                  : juce::Colour(0xfff59e0b).withAlpha(0.12f));
                        brd = isSel ? theme.accent
                                    : (hasFiltered ? juce::Colour(0xff2ecc71).withAlpha(0.45f)
                                                   : theme.panelEdge.withAlpha(0.7f));
                    }
                    else
                    {
                        const bool complete = (static_cast<int>(h.micSamples.size()) >= expectedMics);
                        bg = isSel ? theme.accent.withAlpha(0.28f)
                                   : (complete ? juce::Colour(0xff2ecc71).withAlpha(0.14f)
                                               : juce::Colour(0xfff59e0b).withAlpha(0.14f));
                        brd = isSel ? theme.accent : theme.panelEdge;
                    }
                }

                g.setColour(bg);
                g.fillRoundedRectangle(cellR, 4.0f);
                g.setColour(brd);
                g.drawRoundedRectangle(cellR, 4.0f, isSel ? 1.6f : 1.0f);

                if (foundHit >= 0)
                {
                    const auto &h = zone.hits[static_cast<size_t>(foundHit)];
                    if (activeMicFilter != "*")
                    {
                        const auto *ms = h.findMicSample(activeMicFilter);
                        g.setColour(ms != nullptr ? theme.ink : juce::Colour(0xfff59e0b));
                        g.setFont(uiFont(10.5f));
                        g.drawText(ms != nullptr ? juce::String(ms->fileName)
                                                 : "(missing " + juce::String(activeMicFilter) + ")",
                                   cellR.reduced(6.0f, 0.0f),
                                   juce::Justification::centredLeft,
                                   true);
                    }
                    else
                    {
                        // Multi-mic completeness badge on right of cell (compact vertically centered pill)
                        const int micCnt = static_cast<int>(h.micSamples.size());
                        const bool complete = (micCnt >= expectedMics);
                        const juce::Colour badgeCol = complete ? juce::Colour(0xff2ecc71) : juce::Colour(0xfff59e0b);
                        const float bdgH = std::min(20.0f, cellR.getHeight() - 6.0f);
                        juce::Rectangle<float> bdg {
                            cellR.getRight() - 36.0f, cellR.getCentreY() - bdgH * 0.5f, 32.0f, bdgH};
                        g.setColour(badgeCol.withAlpha(0.20f));
                        g.fillRoundedRectangle(bdg, 3.0f);
                        g.setColour(badgeCol);
                        g.setFont(displayFont(9.0f));
                        g.drawText(juce::String(micCnt) + "/" + juce::String(expectedMics),
                                   bdg,
                                   juce::Justification::centred,
                                   false);

                        g.setColour(theme.ink);
                        g.setFont(uiFont(10.5f));
                        g.drawText(h.name,
                                   cellR.getX() + 6.0f,
                                   cellR.getY(),
                                   std::max(10.0f, bdg.getX() - cellR.getX() - 8.0f),
                                   cellR.getHeight(),
                                   juce::Justification::centredLeft,
                                   true);
                    }
                }
                else
                {
                    g.setColour(theme.inkSoft.withAlpha(0.45f));
                    g.setFont(uiFont(10.0f));
                    g.drawText("+", cellR, juce::Justification::centred, false);
                }

                matrixCellHits.push_back({foundHit, velLayer, c, cellR});
            }
        }
    }

    if (needsScroll)
    {
        juce::Rectangle<float> sbTrack {
            gridArea.getRight() - sbW, gridArea.getY() + colHdrH, sbW, gridArea.getHeight() - colHdrH};
        g.setColour(theme.trough);
        g.fillRoundedRectangle(sbTrack, 3.0f);
        const float visFrac = (gridArea.getHeight() - colHdrH) / totalGridH;
        const float th = std::max(22.0f, sbTrack.getHeight() * visFrac);
        const float maxS = std::max(1.0f, totalGridH - gridArea.getHeight());
        const float ty = sbTrack.getY() + (matrixScrollY / maxS) * (sbTrack.getHeight() - th);
        g.setColour(theme.panelEdge);
        g.fillRoundedRectangle(sbTrack.getX() + 1.0f, ty, sbW - 2.0f, th, 3.0f);
    }

    // =========================================================================
    // 4. LIVE AUDITION MINI-MIXER (Bottom Strip)
    // =========================================================================
    drawCard(g, miniMixerBounds, theme);
    g.setColour(theme.ink);
    g.setFont(displayFont(11.0f));
    g.drawText("LIVE AUDITION MINI-MIXER (SOLO / MUTE / PHASE / LEVEL)",
               miniMixerBounds.getX() + 12.0f,
               miniMixerBounds.getY() + 6.0f,
               miniMixerBounds.getWidth() - 24.0f,
               16.0f,
               juce::Justification::centredLeft,
               true);

    miniMixerHits.clear();
    {
        auto mArea = miniMixerBounds.withTrimmedTop(24.0f).reduced(10.0f, 6.0f);
        const float stripW = 112.0f;
        const float totalW = static_cast<float>(relevantMics.size()) * (stripW + 6.0f);
        miniMixerScrollX = juce::jlimit(0.0f, std::max(0.0f, totalW - mArea.getWidth()), miniMixerScrollX);

        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(mArea.toNearestInt());

        float sx = mArea.getX() - miniMixerScrollX;
        for (int mIdx : relevantMics)
        {
            const auto &m = project.mics[static_cast<size_t>(mIdx)];
            float lvl = m.defaultLevel;
            bool muted = false, soloed = false, phase = m.defaultPhaseInvert;
            if (auto it = auditionMicOverrides.find(m.name); it != auditionMicOverrides.end())
            {
                lvl = it->second.level;
                muted = it->second.mute;
                soloed = it->second.solo;
                phase = it->second.phaseInvert;
            }

            juce::Rectangle<float> sr {sx, mArea.getY(), stripW, mArea.getHeight()};
            g.setColour(theme.trough);
            g.fillRoundedRectangle(sr, 6.0f);
            g.setColour(soloed ? juce::Colour(0xfff59e0b)
                               : (muted ? juce::Colour(0xffef4444).withAlpha(0.55f) : theme.panelEdge.withAlpha(0.7f)));
            g.drawRoundedRectangle(sr, 6.0f, soloed ? 1.5f : 1.0f);

            const bool isClose = (m.scope == "piece" && !m.ownerPieceId.empty());
            g.setColour(isClose ? juce::Colour(0xfff59e0b) : juce::Colour(0xff2ecc71));
            g.fillRoundedRectangle(sr.getX() + 4.0f, sr.getY() + 4.0f, sr.getWidth() - 8.0f, 3.0f, 1.5f);

            g.setColour(theme.ink);
            g.setFont(displayFont(10.5f));
            g.drawText(m.title.empty() ? m.name : m.title,
                       sr.getX() + 6.0f,
                       sr.getY() + 10.0f,
                       sr.getWidth() - 12.0f,
                       16.0f,
                       juce::Justification::centred,
                       true);

            // S / M / Ø row
            const float btnRowY = sr.getY() + 30.0f;
            const float bw = (sr.getWidth() - 18.0f) / 3.0f;
            juce::Rectangle<float> sR {sr.getX() + 6.0f, btnRowY, bw, 20.0f};
            juce::Rectangle<float> mR {sR.getRight() + 3.0f, btnRowY, bw, 20.0f};
            juce::Rectangle<float> pR {mR.getRight() + 3.0f, btnRowY, bw, 20.0f};

            drawPillButton(g,
                           sR,
                           "S",
                           soloed ? juce::Colour(0xfff59e0b) : theme.panel,
                           theme.panelEdge.withAlpha(0.7f),
                           soloed ? juce::Colours::black : theme.inkSoft,
                           9.5f,
                           3.0f);
            drawPillButton(g,
                           mR,
                           "M",
                           muted ? juce::Colour(0xffef4444) : theme.panel,
                           theme.panelEdge.withAlpha(0.7f),
                           muted ? juce::Colours::white : theme.inkSoft,
                           9.5f,
                           3.0f);
            drawPillButton(g,
                           pR,
                           juce::String::fromUTF8("\xc3\x98"),
                           phase ? theme.accent : theme.panel,
                           theme.panelEdge.withAlpha(0.7f),
                           phase ? juce::Colours::white : theme.inkSoft,
                           10.0f,
                           3.0f);

            // Horizontal level fader bar
            juce::Rectangle<float> fR {sr.getX() + 6.0f, sr.getBottom() - 26.0f, sr.getWidth() - 12.0f, 20.0f};
            g.setColour(theme.panel);
            g.fillRoundedRectangle(fR, 4.0f);
            g.setColour(theme.panelEdge.withAlpha(0.7f));
            g.drawRoundedRectangle(fR, 4.0f, 1.0f);
            const float norm = std::clamp(lvl / 1.5f, 0.0f, 1.0f);
            g.setColour(theme.accent.withAlpha(0.55f));
            g.fillRoundedRectangle(
                fR.getX() + 1.0f, fR.getY() + 1.0f, (fR.getWidth() - 2.0f) * norm, fR.getHeight() - 2.0f, 3.0f);

            const float db = (lvl > 0.0001f) ? 20.0f * std::log10(lvl) : -60.0f;
            char dbStr[20];
            std::snprintf(dbStr, sizeof(dbStr), "%+.1f dB", db);
            g.setColour(theme.ink);
            g.setFont(uiFont(9.5f));
            g.drawText(dbStr, fR, juce::Justification::centred, false);

            miniMixerHits.push_back({m.name, sr, sR, mR, pR, fR});
            sx += stripW + 6.0f;
        }
    }

    // =========================================================================
    // 5. RIGHT INSPECTOR (Zone MIDI Multi-Notes + Selected Hit Waveform & Scrollable Mic Files)
    // =========================================================================
    drawCard(g, zoneNotesCardBounds, theme);
    g.setColour(theme.ink);
    g.setFont(displayFont(12.0f));
    g.drawText("ZONE SETTINGS & MIDI NOTES",
               zoneNotesCardBounds.getX() + 12.0f,
               zoneNotesCardBounds.getY() + 10.0f,
               zoneNotesCardBounds.getWidth() - 24.0f,
               18.0f,
               juce::Justification::centredLeft,
               false);

    g.setColour(theme.inkSoft);
    g.setFont(uiFont(11.5f));
    g.drawText("Zone Name:",
               zoneNotesCardBounds.getX() + 12.0f,
               zoneNotesCardBounds.getY() + 34.0f,
               74.0f,
               24.0f,
               juce::Justification::centredLeft,
               false);

    // Multi-Note Chips tray
    juce::Rectangle<float> chipTray {zoneNotesCardBounds.getX() + 12.0f,
                                     zoneNotesCardBounds.getY() + 66.0f,
                                     zoneNotesCardBounds.getWidth() - 24.0f,
                                     66.0f};
    g.setColour(theme.trough);
    g.fillRoundedRectangle(chipTray, 6.0f);
    g.setColour(theme.panelEdge.withAlpha(0.7f));
    g.drawRoundedRectangle(chipTray, 6.0f, 1.0f);

    noteChipHits.clear();
    const auto allNotes = zone.getAllNotes();
    if (allNotes.empty())
    {
        g.setColour(theme.inkSoft);
        g.setFont(uiFont(11.0f));
        g.drawText("No MIDI notes mapped", chipTray, juce::Justification::centred, false);
    }
    else
    {
        const float cw = (chipTray.getWidth() - 20.0f) / 3.0f;
        const float ch = 24.0f;
        for (size_t ni = 0; ni < allNotes.size() && ni < 6; ++ni)
        {
            const int col = static_cast<int>(ni % 3);
            const int row = static_cast<int>(ni / 3);
            juce::Rectangle<float> cr {chipTray.getX() + 6.0f + static_cast<float>(col) * (cw + 4.0f),
                                       chipTray.getY() + 6.0f + static_cast<float>(row) * (ch + 6.0f),
                                       cw,
                                       ch};
            drawPillButton(g,
                           cr,
                           shortMidiNote(allNotes[ni]) + " x",
                           theme.accent.withAlpha(0.18f),
                           theme.accent.withAlpha(0.75f),
                           theme.ink,
                           10.5f,
                           4.0f);
            noteChipHits.push_back({allNotes[ni], cr});
        }
    }

    const float nbY = chipTray.getBottom() + 8.0f;
    const float halfW = (zoneNotesCardBounds.getWidth() - 30.0f) * 0.5f;
    btnMidiLearn = {zoneNotesCardBounds.getX() + 12.0f, nbY, halfW, 26.0f};
    btnMidiAddNote = {btnMidiLearn.getRight() + 6.0f, nbY, halfW, 26.0f};
    drawPillButton(g,
                   btnMidiLearn,
                   (midiLearnArmed && !midiLearnAddMode) ? "HIT PAD..." : "LEARN",
                   (midiLearnArmed && !midiLearnAddMode) ? juce::Colour(0xfff59e0b) : theme.trough,
                   theme.panelEdge,
                   (midiLearnArmed && !midiLearnAddMode) ? juce::Colours::black : theme.ink,
                   10.5f);
    drawPillButton(g,
                   btnMidiAddNote,
                   (midiLearnArmed && midiLearnAddMode) ? "HIT PAD..." : "+ ADD NOTE",
                   (midiLearnArmed && midiLearnAddMode) ? juce::Colour(0xfff59e0b) : theme.accent.withAlpha(0.22f),
                   theme.accent,
                   (midiLearnArmed && midiLearnAddMode) ? juce::Colours::black : theme.ink,
                   10.5f);

    btnChokeTarget = {zoneNotesCardBounds.getX() + 12.0f, nbY + 34.0f, zoneNotesCardBounds.getWidth() - 24.0f, 26.0f};
    const juce::String chokeTxt = zone.chokes.empty()
                                      ? "Choke Target: None  v"
                                      : ("Chokes: " + juce::String(zone.chokes.front().instrument) + "  v");
    drawPillButton(g, btnChokeTarget, chokeTxt, theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 10.5f);

    // Hit Waveform & Scrollable Mic File Layers Card
    drawCard(g, hitInspectorCardBounds, theme);
    g.setColour(theme.ink);
    g.setFont(displayFont(12.0f));
    g.drawText("SELECTED HIT & MIC LAYERS",
               hitInspectorCardBounds.getX() + 12.0f,
               hitInspectorCardBounds.getY() + 10.0f,
               hitInspectorCardBounds.getWidth() - 88.0f,
               18.0f,
               juce::Justification::centredLeft,
               true);

    btnPlaySample = {hitInspectorCardBounds.getRight() - 72.0f, hitInspectorCardBounds.getY() + 7.0f, 60.0f, 22.0f};
    drawPillButton(g, btnPlaySample, "Audition", theme.accent, theme.accent, juce::Colours::white, 10.5f, 4.0f);

    waveformPreviewBounds = {hitInspectorCardBounds.getX() + 12.0f,
                             hitInspectorCardBounds.getY() + 34.0f,
                             hitInspectorCardBounds.getWidth() - 24.0f,
                             60.0f};
    g.setColour(theme.trough);
    g.fillRoundedRectangle(waveformPreviewBounds, 6.0f);
    g.setColour(theme.panelEdge.withAlpha(0.7f));
    g.drawRoundedRectangle(waveformPreviewBounds, 6.0f, 1.0f);

    if (!selectedHitWaveform.empty())
    {
        const float barW = (waveformPreviewBounds.getWidth() - 12.0f) / static_cast<float>(selectedHitWaveform.size());
        const float midY = waveformPreviewBounds.getCentreY();
        g.setColour(theme.accent);
        for (size_t i = 0; i < selectedHitWaveform.size(); ++i)
        {
            const float h = selectedHitWaveform[i] * (waveformPreviewBounds.getHeight() - 10.0f);
            g.fillRect(waveformPreviewBounds.getX() + 6.0f + static_cast<float>(i) * barW,
                       midY - h * 0.5f,
                       std::max(1.5f, barW - 1.0f),
                       h);
        }
    }

    btnAddMicLayer = {hitInspectorCardBounds.getX() + 12.0f,
                      hitInspectorCardBounds.getBottom() - 34.0f,
                      hitInspectorCardBounds.getWidth() - 24.0f,
                      24.0f};
    drawPillButton(
        g, btnAddMicLayer, "+ Attach Mic WAV to Hit...", theme.trough, theme.panelEdge, theme.ink, 10.5f, 4.0f);

    hitMicListBounds = {hitInspectorCardBounds.getX() + 12.0f,
                        waveformPreviewBounds.getBottom() + 8.0f,
                        hitInspectorCardBounds.getWidth() - 24.0f,
                        std::max(40.0f, btnAddMicLayer.getY() - (waveformPreviewBounds.getBottom() + 16.0f))};

    micAssignHits.clear();
    if (selectedHitIdx >= 0 && selectedHitIdx < static_cast<int>(zone.hits.size()))
    {
        const auto &hit = zone.hits[static_cast<size_t>(selectedHitIdx)];
        const float rowH = 28.0f;
        const float totalH = static_cast<float>(hit.micSamples.size()) * rowH;
        hitMicListScrollY =
            juce::jlimit(0.0f, std::max(0.0f, totalH - hitMicListBounds.getHeight()), hitMicListScrollY);

        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(hitMicListBounds.toNearestInt());

        float my = hitMicListBounds.getY() - hitMicListScrollY;
        for (size_t mi = 0; mi < hit.micSamples.size(); ++mi)
        {
            const auto &mf = hit.micSamples[mi];
            juce::Rectangle<float> mr {hitMicListBounds.getX(), my, hitMicListBounds.getWidth(), rowH - 4.0f};
            if (mr.getBottom() >= hitMicListBounds.getY() && mr.getY() <= hitMicListBounds.getBottom())
            {
                g.setColour(theme.trough);
                g.fillRoundedRectangle(mr, 4.0f);
                g.setColour(theme.panelEdge.withAlpha(0.7f));
                g.drawRoundedRectangle(mr, 4.0f, 1.0f);

                const float badgeW = std::clamp(static_cast<float>(mf.mic.length()) * 6.8f + 22.0f, 58.0f, 112.0f);
                juce::Rectangle<float> badgeR {mr.getX() + 3.0f, mr.getY() + 2.0f, badgeW, mr.getHeight() - 4.0f};
                drawPillButton(g,
                               badgeR,
                               juce::String(mf.mic) + " v",
                               theme.panel,
                               theme.accent.withAlpha(0.75f),
                               theme.ink,
                               9.5f,
                               3.0f);

                juce::Rectangle<float> delR {mr.getRight() - 20.0f, mr.getY() + 2.0f, 18.0f, mr.getHeight() - 4.0f};
                g.setColour(juce::Colour(0xffef4444));
                g.setFont(displayFont(10.5f));
                g.drawText("x", delR, juce::Justification::centred, false);

                g.setColour(theme.ink);
                g.setFont(uiFont(10.5f));
                g.drawText(mf.fileName,
                           badgeR.getRight() + 6.0f,
                           mr.getY(),
                           std::max(20.0f, delR.getX() - badgeR.getRight() - 8.0f),
                           mr.getHeight(),
                           juce::Justification::centredLeft,
                           true);

                micAssignHits.push_back({static_cast<int>(mi), mf.mic, mr, badgeR, delR});
            }
            my += rowH;
        }
    }
    else
    {
        g.setColour(theme.inkSoft);
        g.setFont(uiFont(11.5f));
        g.drawText("Select a hit cell in the matrix to inspect its microphone layers.",
                   hitMicListBounds,
                   juce::Justification::centred,
                   true);
    }
}

const std::vector<GlorpKitEditorComponent::StageGuide> &GlorpKitEditorComponent::getIdealStageGuides()
{
    static const std::vector<StageGuide> s_guides = {{"kick", "Kick Drum", -155.2f, -329.7f, 345.0f, 320.0f, 1},
                                                     {"snare", "Snare Drum", -212.7f, -259.5f, 180.0f, 140.0f, 4},
                                                     {"hihat", "Hi-Hat", -299.6f, -404.7f, 160.0f, 140.0f, 3},
                                                     {"tom1", "Tom 1 (High Rack)", -122.6f, -420.7f, 138.0f, 125.0f, 5},
                                                     {"tom2", "Tom 2 (Mid Rack)", 15.9f, -408.0f, 155.0f, 135.0f, 6},
                                                     {"tom3", "Tom 3 (Low Rack)", 95.0f, -370.0f, 165.0f, 145.0f, 7},
                                                     {"ftom1", "Floor Tom 1", 107.2f, -272.1f, 195.0f, 175.0f, 9},
                                                     {"ftom2", "Floor Tom 2", 225.0f, -245.0f, 195.0f, 175.0f, 10},
                                                     {"crash1", "Crash 1 (Left)", -235.0f, -502.9f, 190.0f, 150.0f, 2},
                                                     {"ride", "Ride Cymbal", 77.7f, -507.0f, 210.0f, 160.0f, 8},
                                                     {"crash2", "Crash 2 (Right)", 187.3f, -420.8f, 205.0f, 160.0f, 8},
                                                     {"crash3", "Crash 3 / China", 270.0f, -490.0f, 195.0f, 150.0f, 9}};
    return s_guides;
}

int GlorpKitEditorComponent::findMatchingStageGuide(const std::string &name, const std::string &graphicId)
{
    juce::String n = (juce::String(name) + " " + juce::String(graphicId)).toLowerCase().removeCharacters(" _-");
    if (n.contains("kick") || n.contains("kdrum") || n.contains("bd") || n.contains("bassdrum"))
        return 0;
    if (n.contains("snare") || n.contains("sd") || n.contains("snr"))
        return 1;
    if (n.contains("hihat") || n.contains("hh") || n.contains("hat"))
        return 2;
    if (n.contains("floor2") || n.contains("ftom2") || n.contains("floortom2"))
        return 7;
    if (n.contains("floor") || n.contains("ftom") || n.contains("floortom"))
        return 6;
    if (n.contains("tom3") || n.contains("rack3") || n.contains("racktom3") || n.contains("lowrack"))
        return 5;
    if (n.contains("tom2") || n.contains("rack2") || n.contains("racktom2") || n.contains("midtom"))
        return 4;
    if (n.contains("crash3") || n.contains("china") || n.contains("splash"))
        return 11;
    if (n.contains("crash2"))
        return 10;
    if (n.contains("crash1") || n.contains("crash") || n.contains("cymbal"))
        return 8;
    if (n.contains("ride") || n.contains("bell"))
        return 9;
    if (n.contains("tom1") || n.contains("rack1") || n.contains("racktom1") || n.contains("hightom")
        || n.contains("tom"))
        return 3;
    return -1;
}

void GlorpKitEditorComponent::paintStageWorkspace(juce::Graphics &g)
{
    // 1. Canvas Panel
    drawCard(g, canvasPanelBounds, theme);

    g.setColour(theme.ink);
    g.setFont(displayFont(13.0f));
    g.drawText("2D VISUAL STAGE CANVAS",
               canvasPanelBounds.getX() + 14.0f,
               canvasPanelBounds.getY() + 8.0f,
               210.0f,
               24.0f,
               juce::Justification::centredLeft,
               false);

    float tx = canvasPanelBounds.getRight() - 12.0f;
    const float ty = canvasPanelBounds.getY() + 8.0f;
    const float th = 24.0f;
    auto placeBtn = [&](juce::Rectangle<float> &r, float w, const juce::String &txt, bool active)
    {
        r = {tx - w, ty, w, th};
        tx = r.getX() - 6.0f;
        drawPillButton(g,
                       r,
                       txt,
                       active ? theme.accent : theme.trough,
                       active ? theme.accent : theme.panelEdge.withAlpha(0.7f),
                       active ? juce::Colours::white : theme.ink,
                       10.5f,
                       4.0f);
    };
    placeBtn(btnResetLayout, 56.0f, "Reset", false);
    placeBtn(btnSendBack, 50.0f, "Back", false);
    placeBtn(btnBringFront, 54.0f, "Front", false);
    placeBtn(btnPreviewKit, 68.0f, "Preview", previewKitMode);
    placeBtn(btnSafeZone, 76.0f, "Safe Zone", showSafeZone);
    placeBtn(btnSnapGrid, 50.0f, "Grid", snapToGrid);
    placeBtn(btnStageImportOra, 86.0f, "Import .ORA", false);

    juce::Colour stageBg = theme.isDark ? juce::Colour(0xff14161e) : juce::Colour(0xfff1f3f8);
    g.setColour(stageBg);
    g.fillRoundedRectangle(canvasViewportBounds, 6.0f);
    g.setColour(theme.panelEdge);
    g.drawRoundedRectangle(canvasViewportBounds, 6.0f, 1.0f);

    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(canvasViewportBounds.reduced(2.0f).toNearestInt());

        if (snapToGrid)
        {
            g.setColour(theme.inkSoft.withAlpha(0.14f));
            for (int gx = 1; gx < 10; ++gx)
                g.drawVerticalLine(
                    static_cast<int>(canvasViewportBounds.getX()
                                     + canvasViewportBounds.getWidth() * (static_cast<float>(gx) / 10.0f)),
                    canvasViewportBounds.getY(),
                    canvasViewportBounds.getBottom());
            for (int gy = 1; gy < 6; ++gy)
                g.drawHorizontalLine(
                    static_cast<int>(canvasViewportBounds.getY()
                                     + canvasViewportBounds.getHeight() * (static_cast<float>(gy) / 6.0f)),
                    canvasViewportBounds.getX(),
                    canvasViewportBounds.getRight());
        }

        const float W = canvasViewportBounds.getWidth();
        const float H = canvasViewportBounds.getHeight();
        const float scale = std::min(W / 880.0f, H / 620.0f);
        const float cx = canvasViewportBounds.getX() + W * 0.50f;
        const float gy = canvasViewportBounds.getY() + H * 0.94f;

        if (showSafeZone)
        {
            const juce::Rectangle<float> stageFrame {
                cx - 440.0f * scale, gy - 582.8f * scale, 880.0f * scale, 620.0f * scale};
            g.setColour(theme.accent.withAlpha(0.55f));
            g.drawRect(stageFrame, 1.4f);
            const float dash[2] = {4.0f, 4.0f};
            g.setColour(theme.inkSoft.withAlpha(0.25f));
            g.drawDashedLine(juce::Line<float>(cx, stageFrame.getY(), cx, stageFrame.getBottom()), dash, 2, 1.0f);
            g.drawDashedLine(juce::Line<float>(stageFrame.getX(), gy, stageFrame.getRight(), gy), dash, 2, 1.0f);
        }

        const auto &pieces = project.pieces;
        std::vector<int> zSorted(pieces.size());
        for (size_t i = 0; i < pieces.size(); ++i)
            zSorted[i] = static_cast<int>(i);
        std::stable_sort(zSorted.begin(),
                         zSorted.end(),
                         [&](int a, int b)
                         { return pieces[static_cast<size_t>(a)].zOrder < pieces[static_cast<size_t>(b)].zOrder; });

        for (int idx : zSorted)
        {
            const auto &p = pieces[static_cast<size_t>(idx)];
            if (!p.visible || idx >= static_cast<int>(pieceSprites.size()))
                continue;
            const auto &sp = pieceSprites[static_cast<size_t>(idx)];
            const bool isSel = (idx == selectedPieceIdx);
            const float baseAlpha = previewKitMode ? 1.0f : (isSel ? 1.0f : 0.35f);

            const float glowAlpha = std::max(sp.flash, isSel ? 0.42f : 0.0f);
            if (glowAlpha > 0.01f && sp.glowImage.isValid())
            {
                g.setOpacity(juce::jlimit(0.0f, 1.0f, glowAlpha));
                g.drawImage(sp.glowImage, sp.canvasBounds.expanded(10.0f));
                g.setOpacity(1.0f);
            }

            if (sp.rawImage.isValid())
            {
                g.setOpacity(baseAlpha);
                const float pop = 1.0f + sp.flash * 0.05f;
                auto drawRect = sp.canvasBounds.withSizeKeepingCentre(sp.canvasBounds.getWidth() * pop,
                                                                      sp.canvasBounds.getHeight() * pop);
                g.drawImage(sp.rawImage, drawRect);
                g.setOpacity(1.0f);
            }

            if (isSel)
            {
                g.setColour(theme.accent);
                g.drawRect(sp.canvasBounds, 1.6f);
                juce::Rectangle<float> handle {
                    sp.canvasBounds.getRight() - 6.0f, sp.canvasBounds.getBottom() - 6.0f, 12.0f, 12.0f};
                g.fillRect(handle);
            }
        }
    }

    // 2. Stage Right Inspector
    drawCard(g, stageInspectorBounds, theme);
    g.setColour(theme.ink);
    g.setFont(displayFont(12.5f));
    g.drawText("PIECE ARTWORK & LAYOUT",
               stageInspectorBounds.getX() + 12.0f,
               stageInspectorBounds.getY() + 12.0f,
               stageInspectorBounds.getWidth() - 24.0f,
               20.0f,
               juce::Justification::centredLeft,
               false);

    if (selectedPieceIdx >= 0 && selectedPieceIdx < static_cast<int>(project.pieces.size()))
    {
        const auto &p = project.pieces[static_cast<size_t>(selectedPieceIdx)];
        g.setColour(theme.inkSoft);
        g.setFont(uiFont(11.5f));
        g.drawText("Name:",
                   stageInspectorBounds.getX() + 12.0f,
                   stageInspectorBounds.getY() + 42.0f,
                   76.0f,
                   24.0f,
                   juce::Justification::centredLeft,
                   false);
        g.drawText("Piece ID:",
                   stageInspectorBounds.getX() + 12.0f,
                   stageInspectorBounds.getY() + 72.0f,
                   76.0f,
                   24.0f,
                   juce::Justification::centredLeft,
                   false);

        const float y1 = stageInspectorBounds.getY() + 108.0f;
        const float halfW = (stageInspectorBounds.getWidth() - 30.0f) * 0.5f;
        btnBuiltinAsset = {stageInspectorBounds.getX() + 12.0f, y1, halfW, 28.0f};
        btnLoadCustomPng = {btnBuiltinAsset.getRight() + 6.0f, y1, halfW, 28.0f};
        drawPillButton(g,
                       btnBuiltinAsset,
                       "Sprite: " + juce::String(p.graphicId),
                       theme.trough,
                       theme.panelEdge.withAlpha(0.7f),
                       theme.ink,
                       10.5f);
        drawPillButton(g,
                       btnLoadCustomPng,
                       p.customPngBytes.empty() ? "Load PNG..." : "Custom PNG",
                       p.customPngBytes.empty() ? theme.accent : juce::Colour(0xff2ecc71).withAlpha(0.28f),
                       theme.accent,
                       p.customPngBytes.empty() ? juce::Colours::white : theme.ink,
                       10.5f);

        const float y2 = y1 + 38.0f;
        const float pw = (stageInspectorBounds.getWidth() - 36.0f) * 0.25f;
        pillNormX = {stageInspectorBounds.getX() + 12.0f, y2, pw, 42.0f};
        pillNormY = {pillNormX.getRight() + 4.0f, y2, pw, 42.0f};
        pillNormW = {pillNormY.getRight() + 4.0f, y2, pw, 42.0f};
        pillZOrder = {pillNormW.getRight() + 4.0f, y2, pw, 42.0f};

        auto drawMetric = [&](juce::Rectangle<float> r, const char *lbl, const juce::String &val)
        {
            g.setColour(theme.trough);
            g.fillRoundedRectangle(r, 5.0f);
            g.setColour(theme.panelEdge.withAlpha(0.7f));
            g.drawRoundedRectangle(r, 5.0f, 1.0f);
            g.setColour(theme.inkSoft);
            g.setFont(displayFont(9.5f));
            g.drawText(lbl, r.withHeight(18.0f), juce::Justification::centred, false);
            g.setColour(theme.ink);
            g.setFont(displayFont(12.0f));
            g.drawText(val, r.withTrimmedTop(16.0f), juce::Justification::centred, true);
        };
        drawMetric(pillNormX, "POS X", juce::String(p.normX, 1));
        drawMetric(pillNormY, "POS Y", juce::String(p.normY, 1));
        drawMetric(pillNormW, "WIDTH", juce::String(static_cast<int>(p.normW)));
        drawMetric(pillZOrder, "Z-ORD", juce::String(p.zOrder));

        const float y3 = y2 + 52.0f;
        btnOutputBus = {stageInspectorBounds.getX() + 12.0f, y3, halfW, 28.0f};
        btnChokeGroup = {btnOutputBus.getRight() + 6.0f, y3, halfW, 28.0f};
        drawPillButton(g,
                       btnOutputBus,
                       "Bus #" + juce::String(p.outputBus + 1),
                       theme.trough,
                       theme.panelEdge.withAlpha(0.7f),
                       theme.ink,
                       10.5f);
        drawPillButton(g,
                       btnChokeGroup,
                       (p.chokeGroup.empty() || p.chokeGroup == "none") ? "Choke: None"
                                                                        : ("Choke: " + juce::String(p.chokeGroup)),
                       theme.trough,
                       theme.panelEdge.withAlpha(0.7f),
                       theme.ink,
                       10.5f);

        const float y4 = y3 + 38.0f;
        btnGlowColor = {stageInspectorBounds.getX() + 12.0f, y4, stageInspectorBounds.getWidth() - 24.0f, 30.0f};
        g.setColour(theme.trough);
        g.fillRoundedRectangle(btnGlowColor, 5.0f);
        g.setColour(theme.panelEdge);
        g.drawRoundedRectangle(btnGlowColor, 5.0f, 1.0f);
        juce::Rectangle<float> sw {btnGlowColor.getX() + 8.0f, btnGlowColor.getY() + 6.0f, 18.0f, 18.0f};
        g.setColour(hitGlowColour);
        g.fillRoundedRectangle(sw, 4.0f);
        g.setColour(theme.ink);
        g.setFont(displayFont(11.0f));
        g.drawText("Kit Hit Glow: " + juce::String(toHexColourString(hitGlowColour)).toUpperCase(),
                   sw.getRight() + 8.0f,
                   btnGlowColor.getY(),
                   btnGlowColor.getWidth() - 36.0f,
                   btnGlowColor.getHeight(),
                   juce::Justification::centredLeft,
                   false);

        btnStageImportPngs = {
            stageInspectorBounds.getX() + 12.0f, y4 + 38.0f, stageInspectorBounds.getWidth() - 24.0f, 28.0f};
        drawPillButton(
            g, btnStageImportPngs, "Import PNG Assets Folder...", theme.trough, theme.panelEdge, theme.ink, 10.5f);
    }
}

void GlorpKitEditorComponent::paintGuidedTutorialOverlay(juce::Graphics &g)
{
    const auto full = getLocalBounds().toFloat();
    g.setColour(juce::Colours::black.withAlpha(0.62f));
    g.fillRect(full);
    tutorialCardBounds = {full.getCentreX() - 240.0f, full.getCentreY() - 100.0f, 480.0f, 200.0f};
    drawCard(g, tutorialCardBounds, theme, 10.0f);
    g.setColour(theme.ink);
    g.setFont(displayFont(17.0f));
    g.drawText("GlorpKit Studio v3.0 — Quick Tour (" + juce::String(tutorialStep + 1) + "/5)",
               tutorialCardBounds.reduced(16.0f).withHeight(28.0f),
               juce::Justification::centredLeft,
               false);
    static const char *kBody[5] = {
        "Use Smart Import... to scan any studio sample folder and auto-detect Instruments, Zones, Shared vs Close "
        "Mics, Stereo WAVs, Velocity Layers, and Round-Robins.",
        "Switch to the MICS tab to configure kit-wide Shared Mics (Overheads, Rooms) and Piece-Local Close Mics (Snare "
        "Top/Bottom, Kick In/Out) with Mono/Stereo, Pan, Phase, and DAW Bus.",
        "In the SAMPLES tab, drop WAVs directly onto any scoped mic lane to merge them into aligned (Velocity, RR) "
        "hits and audition live with the Solo/Mute/Phase Mini-Mixer.",
        "Switch to the STAGE tab to arrange 2D kit graphics, Z-layer depth, custom PNG sprites, OpenRaster (.ora) "
        "layers, and Hit Glow Color.",
        "Use the EXPORT tab to save instant .glorpproj workspaces, run a Pre-Flight Health Audit, and build zero-copy "
        ".glorpkit packages in the background."};
    g.setColour(theme.inkSoft);
    g.setFont(uiFont(13.0f));
    g.drawFittedText(kBody[juce::jlimit(0, 4, tutorialStep)],
                     tutorialCardBounds.reduced(16.0f).withTrimmedTop(38.0f).withTrimmedBottom(50.0f).toNearestInt(),
                     juce::Justification::topLeft,
                     5);

    const float by = tutorialCardBounds.getBottom() - 42.0f;
    tutorialSkipBtnBounds = {tutorialCardBounds.getX() + 16.0f, by, 84.0f, 30.0f};
    tutorialNextBtnBounds = {tutorialCardBounds.getRight() - 100.0f, by, 84.0f, 30.0f};
    tutorialPrevBtnBounds = {tutorialNextBtnBounds.getX() - 90.0f, by, 84.0f, 30.0f};
    drawPillButton(g, tutorialSkipBtnBounds, "Close", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 11.5f);
    drawPillButton(g, tutorialPrevBtnBounds, "Prev", theme.trough, theme.panelEdge.withAlpha(0.7f), theme.ink, 11.5f);
    drawPillButton(g,
                   tutorialNextBtnBounds,
                   tutorialStep < 4 ? "Next" : "Done",
                   theme.accent,
                   theme.accent,
                   juce::Colours::white,
                   11.5f);
}

//==============================================================================
// Mouse / Keyboard Interaction
//==============================================================================
int GlorpKitEditorComponent::canvasPieceAt(juce::Point<float> pt) const
{
    const auto &pieces = project.pieces;
    std::vector<int> zSorted(pieces.size());
    for (size_t i = 0; i < pieces.size(); ++i)
        zSorted[i] = static_cast<int>(i);
    std::stable_sort(zSorted.begin(),
                     zSorted.end(),
                     [&](int a, int b)
                     { return pieces[static_cast<size_t>(a)].zOrder > pieces[static_cast<size_t>(b)].zOrder; });
    for (int idx : zSorted)
    {
        if (!pieces[static_cast<size_t>(idx)].visible)
            continue;
        if (idx < static_cast<int>(pieceSprites.size())
            && pieceSprites[static_cast<size_t>(idx)].canvasBounds.contains(pt))
            return idx;
    }
    return -1;
}

void GlorpKitEditorComponent::mouseDown(const juce::MouseEvent &e)
{
    const auto pt = e.position;

    if (tutorialActive)
    {
        if (tutorialSkipBtnBounds.contains(pt))
            setTutorialVisible(false, 0);
        else if (tutorialPrevBtnBounds.contains(pt))
            prevTutorialStep();
        else if (tutorialNextBtnBounds.contains(pt))
            nextTutorialStep();
        return;
    }

    // Header Tabs & Buttons
    if (tabMicsBounds.contains(pt))
    {
        setActiveTab(StudioTab::mics);
        return;
    }
    if (tabSamplesBounds.contains(pt))
    {
        setActiveTab(StudioTab::samples);
        return;
    }
    if (tabStageBounds.contains(pt))
    {
        setActiveTab(StudioTab::stage);
        return;
    }
    if (tabExportBounds.contains(pt))
    {
        setActiveTab(StudioTab::exportKit);
        return;
    }

    if (btnNewKit.contains(pt))
    {
        pushUndoState("New Blank Kit");
        project.createNewBlankKit();
        selectedPieceIdx = -1;
        selectedZoneIdx = 0;
        selectedHitIdx = 0;
        expandedPieces.clear();
        auditionMicOverrides.clear();
        rebuildPieceSprites();
        updateChildVisibility();
        showStatusToast("Created blank kit project");
        repaint();
        return;
    }
    if (btnOpenKit.contains(pt))
    {
        promptOpenAny();
        return;
    }
    if (btnSmartImport.contains(pt))
    {
        promptSmartImportFolder();
        return;
    }
    if (btnSaveProj.contains(pt))
    {
        promptSaveWorkspaceProject();
        return;
    }
    if (btnBuildKit.contains(pt))
    {
        setActiveTab(StudioTab::exportKit);
        return;
    }
    if (btnUndo.contains(pt))
    {
        undo();
        return;
    }
    if (btnRedo.contains(pt))
    {
        redo();
        return;
    }
    if (btnAudioSettings.contains(pt))
    {
        showAudioSettingsDialog();
        return;
    }
    if (btnThemeToggle.contains(pt))
    {
        setDarkTheme(!theme.isDark);
        return;
    }

    // Left Kit Tree Sidebar
    if (btnAddPiece.contains(pt))
    {
        promptAddPiece();
        return;
    }
    if (btnDupPiece.contains(pt) && selectedPieceIdx >= 0)
    {
        pushUndoState("Duplicate Piece");
        const int ni = project.duplicatePiece(selectedPieceIdx);
        rebuildPieceSprites();
        selectPiece(ni, false);
        return;
    }
    if (btnDelPiece.contains(pt) && selectedPieceIdx >= 0)
    {
        pushUndoState("Delete Piece");
        project.deletePiece(selectedPieceIdx);
        rebuildPieceSprites();
        selectPiece(std::min(selectedPieceIdx, static_cast<int>(project.pieces.size()) - 1), false);
        return;
    }

    for (const auto &row : treeRowHits)
    {
        if (!row.rowBounds.contains(pt))
            continue;
        if (row.zoneIndex >= 0)
        {
            if (row.pieceIndex != selectedPieceIdx)
                selectPiece(row.pieceIndex, false);
            selectZone(row.zoneIndex, true);
            return;
        }
        if (row.expandBounds.contains(pt))
        {
            const auto &pid = project.pieces[static_cast<size_t>(row.pieceIndex)].id;
            if (expandedPieces.count(pid) > 0)
                expandedPieces.erase(pid);
            else
                expandedPieces.insert(pid);
            repaint();
            return;
        }
        if (row.hitBounds.contains(pt))
        {
            selectPiece(row.pieceIndex, true);
            return;
        }
        if (!row.visBounds.isEmpty() && row.visBounds.contains(pt))
        {
            project.pieces[static_cast<size_t>(row.pieceIndex)].visible =
                !project.pieces[static_cast<size_t>(row.pieceIndex)].visible;
            repaint();
            return;
        }
        if (!row.upBounds.isEmpty() && row.upBounds.contains(pt))
        {
            pushUndoState("Move Piece Forward");
            project.movePieceZOrder(row.pieceIndex, +1);
            repaint();
            return;
        }
        if (!row.downBounds.isEmpty() && row.downBounds.contains(pt))
        {
            pushUndoState("Move Piece Back");
            project.movePieceZOrder(row.pieceIndex, -1);
            repaint();
            return;
        }
        selectPiece(row.pieceIndex, false);
        return;
    }

    // SAMPLES TAB INTERACTION
    if (activeTab == StudioTab::samples)
    {
        if (project.pieces.empty())
        {
            if (btnBlankSmartImport.contains(pt))
                promptSmartImportFolder();
            else if (btnBlankAddPiece.contains(pt))
                promptAddPiece();
            else if (btnBlankImportOra.contains(pt))
                promptImportOpenRaster();
            return;
        }

        if (selectedPieceIdx < 0 || selectedPieceIdx >= static_cast<int>(project.pieces.size()))
            return;
        auto &piece = project.pieces[static_cast<size_t>(selectedPieceIdx)];
        if (selectedZoneIdx < 0 || selectedZoneIdx >= static_cast<int>(piece.zones.size()))
            return;
        auto &zone = piece.zones[static_cast<size_t>(selectedZoneIdx)];

        // Zone Header buttons
        if (btnAddZone.contains(pt))
        {
            promptAddZone();
            return;
        }
        if (btnDeleteZone.contains(pt) && piece.zones.size() > 1)
        {
            pushUndoState("Delete Zone");
            std::string err;
            if (project.deleteZone(selectedPieceIdx, selectedZoneIdx, err))
                selectZone(std::max(0, selectedZoneIdx - 1), false);
            return;
        }
        if (!btnZoneScrollLeft.isEmpty() && btnZoneScrollLeft.contains(pt))
        {
            zoneScrollX = std::max(0.0f, zoneScrollX - 120.0f);
            repaint();
            return;
        }
        if (!btnZoneScrollRight.isEmpty() && btnZoneScrollRight.contains(pt))
        {
            zoneScrollX = std::min(maxZoneScrollX, zoneScrollX + 120.0f);
            repaint();
            return;
        }
        if (zoneTabBarBounds.contains(pt))
        {
            for (const auto &zt : zoneTabHits)
            {
                if (zt.bounds.contains(pt))
                {
                    selectZone(zt.zoneIndex, true);
                    return;
                }
            }
        }

        if (btnVelDown.contains(pt))
        {
            pushUndoState("Decrease Velocity Layers");
            project.setZoneGridDimensions(
                selectedPieceIdx, selectedZoneIdx, zone.numVelocityLayers - 1, zone.numRoundRobins);
            repaint();
            return;
        }
        if (btnVelUp.contains(pt))
        {
            pushUndoState("Increase Velocity Layers");
            project.setZoneGridDimensions(
                selectedPieceIdx, selectedZoneIdx, zone.numVelocityLayers + 1, zone.numRoundRobins);
            repaint();
            return;
        }
        if (btnRrDown.contains(pt))
        {
            pushUndoState("Decrease Round Robins");
            project.setZoneGridDimensions(
                selectedPieceIdx, selectedZoneIdx, zone.numVelocityLayers, zone.numRoundRobins - 1);
            repaint();
            return;
        }
        if (btnRrUp.contains(pt))
        {
            pushUndoState("Increase Round Robins");
            project.setZoneGridDimensions(
                selectedPieceIdx, selectedZoneIdx, zone.numVelocityLayers, zone.numRoundRobins + 1);
            repaint();
            return;
        }
        if (btnAutoPower.contains(pt))
        {
            pushUndoState("Auto Compute Zone Powers");
            project.autoComputeZonePowers(selectedPieceIdx, selectedZoneIdx);
            reloadActiveZoneIntoEngine();
            showStatusToast("Recomputed hit powers from audio RMS/Peak");
            return;
        }
        if (btnImportZoneWavs.contains(pt))
        {
            const std::string mic = (activeMicFilter != "*") ? activeMicFilter : targetImportMic;
            promptImportWavsForMic(mic);
            return;
        }

        // Scoped Multi-Mic Drop Lanes
        for (const auto &ml : micDropLaneHits)
        {
            if (!ml.addBtnBounds.isEmpty() && ml.addBtnBounds.contains(pt))
            {
                targetImportMic = ml.micId;
                activeMicFilter = ml.micId;
                promptImportWavsForMic(ml.micId);
                return;
            }
            if (ml.bounds.contains(pt))
            {
                activeMicFilter = ml.micId;
                if (ml.micId != "*")
                    targetImportMic = ml.micId;
                rebuildSelectedHitWaveform();
                repaint();
                return;
            }
        }

        // Matrix Cells
        if (matrixAreaBounds.contains(pt))
        {
            for (const auto &cell : matrixCellHits)
            {
                if (!cell.bounds.contains(pt))
                    continue;
                if (e.mods.isPopupMenu())
                {
                    showMatrixCellContextMenu(cell);
                    return;
                }
                if (cell.hitIndex >= 0)
                {
                    selectHit(cell.hitIndex, true);
                    isPotentialMatrixDrag = true;
                    dragMatrixHitIdx = cell.hitIndex;
                    dragMatrixSourceVel = cell.velLayer;
                    dragMatrixSourceRr = cell.rrIndex;
                    dragMatrixStartPos = pt;
                    dragMatrixMousePos = pt;
                }
                else
                {
                    promptImportWavForSpecificCell(cell.velLayer, cell.rrIndex);
                }
                return;
            }
        }

        // Live Audition Mini-Mixer
        for (const auto &mm : miniMixerHits)
        {
            auto ensureEntry = [&]() -> AuditionMicOverride &
            {
                auto it = auditionMicOverrides.find(mm.micId);
                if (it == auditionMicOverrides.end())
                {
                    AuditionMicOverride ov;
                    const int mi = project.findMicIndex(mm.micId);
                    if (mi >= 0)
                    {
                        ov.level = project.mics[static_cast<size_t>(mi)].defaultLevel;
                        ov.phaseInvert = project.mics[static_cast<size_t>(mi)].defaultPhaseInvert;
                    }
                    it = auditionMicOverrides.emplace(mm.micId, ov).first;
                }
                return it->second;
            };
            if (mm.soloBounds.contains(pt))
            {
                auto &ov = ensureEntry();
                ov.solo = !ov.solo;
                syncAuditionOverridesToSampler();
                triggerAuditionForZone(selectedPieceIdx, selectedZoneIdx);
                return;
            }
            if (mm.muteBounds.contains(pt))
            {
                auto &ov = ensureEntry();
                ov.mute = !ov.mute;
                syncAuditionOverridesToSampler();
                triggerAuditionForZone(selectedPieceIdx, selectedZoneIdx);
                return;
            }
            if (mm.phaseBounds.contains(pt))
            {
                auto &ov = ensureEntry();
                ov.phaseInvert = !ov.phaseInvert;
                syncAuditionOverridesToSampler();
                triggerAuditionForZone(selectedPieceIdx, selectedZoneIdx);
                return;
            }
            if (mm.faderBounds.contains(pt))
            {
                auto &ov = ensureEntry();
                const float norm =
                    std::clamp((pt.x - mm.faderBounds.getX()) / std::max(1.0f, mm.faderBounds.getWidth()), 0.0f, 1.0f);
                ov.level = norm * 1.5f;
                draggingMiniMixerMic = mm.micId;
                draggingMiniMixerTrack = mm.faderBounds;
                syncAuditionOverridesToSampler();
                repaint();
                return;
            }
        }

        // Right Inspector: Multi-Note Chips + Learn / + Add + Choke + Hit Mic Layers
        for (const auto &nc : noteChipHits)
        {
            if (nc.bounds.contains(pt))
            {
                pushUndoState("Remove Zone MIDI Note");
                zone.removeMidiNote(nc.midiNote);
                repaint();
                return;
            }
        }
        if (btnMidiLearn.contains(pt))
        {
            midiLearnArmed = !(midiLearnArmed && !midiLearnAddMode);
            midiLearnAddMode = false;
            showStatusToast(midiLearnArmed ? "Hit a MIDI pad to replace primary note..." : "MIDI Learn cancelled");
            repaint();
            return;
        }
        if (btnMidiAddNote.contains(pt))
        {
            if (e.mods.isPopupMenu() || !audioDeviceActive)
            {
                // Also allow manual note picker popup
                juce::PopupMenu m;
                for (int n = 24; n <= 84; ++n)
                    m.addItem(n + 1, shortMidiNote(n) + " (" + juce::String(n) + ")");
                m.showMenuAsync(juce::PopupMenu::Options(),
                                [this](int res)
                                {
                                    if (res >= 25 && selectedPieceIdx >= 0)
                                    {
                                        auto &z = project.pieces[static_cast<size_t>(selectedPieceIdx)]
                                                      .zones[static_cast<size_t>(selectedZoneIdx)];
                                        pushUndoState("Add Zone MIDI Note");
                                        z.addMidiNote(res - 1);
                                        repaint();
                                    }
                                });
                return;
            }
            midiLearnArmed = !(midiLearnArmed && midiLearnAddMode);
            midiLearnAddMode = true;
            showStatusToast(midiLearnArmed ? "Hit a MIDI pad to ADD an extra trigger note..." : "MIDI Learn cancelled");
            repaint();
            return;
        }
        if (btnChokeTarget.contains(pt))
        {
            showChokeTargetMenu();
            return;
        }
        if (btnPlaySample.contains(pt))
        {
            triggerAuditionForZone(selectedPieceIdx, selectedZoneIdx);
            return;
        }
        if (btnAddMicLayer.contains(pt))
        {
            promptAddMicLayerToSelectedHit();
            return;
        }
        for (const auto &mr : micAssignHits)
        {
            if (mr.delBounds.contains(pt))
            {
                deleteMicLayerFromSelectedHit(mr.micSampleIdx);
                return;
            }
            if (mr.badgeBounds.contains(pt))
            {
                promptReassignMicForSample(mr.micSampleIdx);
                return;
            }
            if (mr.bounds.contains(pt))
            {
                waveformPreviewMic = mr.micName;
                rebuildSelectedHitWaveform();
                repaint();
                return;
            }
        }
        return;
    }

    // STAGE TAB INTERACTION
    if (activeTab == StudioTab::stage)
    {
        if (btnSnapGrid.contains(pt))
        {
            snapToGrid = !snapToGrid;
            repaint();
            return;
        }
        if (btnSafeZone.contains(pt))
        {
            showSafeZone = !showSafeZone;
            repaint();
            return;
        }
        if (btnPreviewKit.contains(pt))
        {
            previewKitMode = !previewKitMode;
            repaint();
            return;
        }
        if (btnStageImportOra.contains(pt))
        {
            promptImportOpenRaster();
            return;
        }
        if (btnStageImportPngs.contains(pt))
        {
            promptImportAssetsFolder();
            return;
        }
        if (btnGlowColor.contains(pt))
        {
            showHitGlowColorMenu();
            return;
        }
        if (btnBringFront.contains(pt) && selectedPieceIdx >= 0)
        {
            pushUndoState("Bring Piece to Front");
            project.bringPieceToFront(selectedPieceIdx);
            repaint();
            return;
        }
        if (btnSendBack.contains(pt) && selectedPieceIdx >= 0)
        {
            pushUndoState("Send Piece to Back");
            project.sendPieceToBack(selectedPieceIdx);
            repaint();
            return;
        }
        if (btnResetLayout.contains(pt) && selectedPieceIdx >= 0)
        {
            auto &p = project.pieces[static_cast<size_t>(selectedPieceIdx)];
            if (const auto *d = findDefaultPieceLayout(p.id.empty() ? p.name : p.id))
            {
                pushUndoState("Reset Piece Layout");
                p.normX = d->x;
                p.normY = d->y;
                p.normW = d->w;
                computeCanvasPieceBounds();
                repaint();
            }
            return;
        }
        if (btnBuiltinAsset.contains(pt) && selectedPieceIdx >= 0)
        {
            showBuiltinAssetMenu();
            return;
        }
        if (btnLoadCustomPng.contains(pt) && selectedPieceIdx >= 0)
        {
            promptLoadCustomPng();
            return;
        }
        if (btnOutputBus.contains(pt) && selectedPieceIdx >= 0)
        {
            showOutputBusMenu();
            return;
        }
        if (btnChokeGroup.contains(pt) && selectedPieceIdx >= 0)
        {
            showChokeGroupMenu();
            return;
        }

        if (canvasViewportBounds.contains(pt))
        {
            const int hitPiece = canvasPieceAt(pt);
            if (hitPiece >= 0)
            {
                selectPiece(hitPiece, true);
                const auto &sp = pieceSprites[static_cast<size_t>(hitPiece)];
                juce::Rectangle<float> handle {
                    sp.canvasBounds.getRight() - 10.0f, sp.canvasBounds.getBottom() - 10.0f, 20.0f, 20.0f};
                preInteractionProject = project;
                isCapturingInteraction = true;
                dragStartPos = pt;
                dragStartX = project.pieces[static_cast<size_t>(hitPiece)].normX;
                dragStartY = project.pieces[static_cast<size_t>(hitPiece)].normY;
                dragStartW = project.pieces[static_cast<size_t>(hitPiece)].normW;
                if (handle.contains(pt))
                    isResizingCanvasPiece = true;
                else
                    isDraggingCanvasPiece = true;
            }
        }
    }
}

void GlorpKitEditorComponent::mouseDrag(const juce::MouseEvent &e)
{
    const auto pt = e.position;

    if (!draggingMiniMixerMic.empty())
    {
        const float norm = std::clamp(
            (pt.x - draggingMiniMixerTrack.getX()) / std::max(1.0f, draggingMiniMixerTrack.getWidth()), 0.0f, 1.0f);
        auditionMicOverrides[draggingMiniMixerMic].level = norm * 1.5f;
        syncAuditionOverridesToSampler();
        repaint();
        return;
    }

    if (isPotentialMatrixDrag && !isDraggingMatrixHit)
    {
        if (pt.getDistanceFrom(dragMatrixStartPos) > 6.0f)
            isDraggingMatrixHit = true;
    }
    if (isDraggingMatrixHit)
    {
        dragMatrixMousePos = pt;
        repaint();
        return;
    }

    if ((isDraggingCanvasPiece || isResizingCanvasPiece) && selectedPieceIdx >= 0
        && selectedPieceIdx < static_cast<int>(project.pieces.size()))
    {
        auto &p = project.pieces[static_cast<size_t>(selectedPieceIdx)];
        const float scale =
            std::min(canvasViewportBounds.getWidth() / 880.0f, canvasViewportBounds.getHeight() / 620.0f);
        const float invScale = (scale > 0.001f) ? (1.0f / scale) : 1.0f;
        const float dx = (pt.x - dragStartPos.x) * invScale;
        const float dy = (pt.y - dragStartPos.y) * invScale;

        if (isResizingCanvasPiece)
            p.normW = juce::jlimit(64.0f, 420.0f, dragStartW + dx);
        else
        {
            p.normX = dragStartX + dx;
            p.normY = dragStartY + dy;
        }
        computeCanvasPieceBounds();
        repaint();
    }
}

void GlorpKitEditorComponent::mouseUp(const juce::MouseEvent &e)
{
    draggingMiniMixerMic.clear();

    if (isDraggingMatrixHit && selectedPieceIdx >= 0 && selectedZoneIdx >= 0)
    {
        for (const auto &cell : matrixCellHits)
        {
            if (cell.bounds.contains(e.position))
            {
                if (cell.velLayer != dragMatrixSourceVel || cell.rrIndex != dragMatrixSourceRr)
                {
                    pushUndoState("Move Hit Cell");
                    if (cell.hitIndex >= 0 && cell.hitIndex != dragMatrixHitIdx)
                        project.swapSampleCells(selectedPieceIdx, selectedZoneIdx, dragMatrixHitIdx, cell.hitIndex);
                    else
                        project.moveSampleToCell(
                            selectedPieceIdx, selectedZoneIdx, dragMatrixHitIdx, cell.velLayer, cell.rrIndex);
                    reloadActiveZoneIntoEngine();
                }
                break;
            }
        }
        isDraggingMatrixHit = false;
        isPotentialMatrixDrag = false;
        dragMatrixHitIdx = -1;
        repaint();
        return;
    }
    isPotentialMatrixDrag = false;

    if ((isDraggingCanvasPiece || isResizingCanvasPiece) && isCapturingInteraction)
    {
        HistorySnapshot snap;
        snap.project = preInteractionProject;
        snap.selectedPieceIdx = selectedPieceIdx;
        snap.selectedZoneIdx = selectedZoneIdx;
        snap.actionDescription = isResizingCanvasPiece ? "Resize Piece" : "Move Piece";
        undoStack.push_back(std::move(snap));
        if (undoStack.size() > 40)
            undoStack.erase(undoStack.begin());
        redoStack.clear();
    }
    isDraggingCanvasPiece = false;
    isResizingCanvasPiece = false;
    isCapturingInteraction = false;
}

void GlorpKitEditorComponent::mouseDoubleClick(const juce::MouseEvent &e)
{
    for (const auto &mm : miniMixerHits)
    {
        if (mm.faderBounds.contains(e.position))
        {
            const int mi = project.findMicIndex(mm.micId);
            const float defLvl = (mi >= 0) ? project.mics[static_cast<size_t>(mi)].defaultLevel : 1.0f;
            auditionMicOverrides[mm.micId].level = defLvl;
            syncAuditionOverridesToSampler();
            repaint();
            return;
        }
    }
}

void GlorpKitEditorComponent::mouseMove(const juce::MouseEvent &e)
{
    if (activeTab == StudioTab::stage && canvasViewportBounds.contains(e.position))
    {
        const int hit = canvasPieceAt(e.position);
        setMouseCursor(hit >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }
    else
    {
        setMouseCursor(juce::MouseCursor::NormalCursor);
    }
}

void GlorpKitEditorComponent::mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &wheel)
{
    if (treeViewportBounds.contains(e.position))
    {
        treeScrollY -= wheel.deltaY * 55.0f;
        repaint();
        return;
    }

    if (activeTab == StudioTab::samples)
    {
        if (zoneTabBarBounds.contains(e.position) || btnZoneScrollLeft.contains(e.position)
            || btnZoneScrollRight.contains(e.position))
        {
            if (maxZoneScrollX > 0.0f)
            {
                const float dx = (std::abs(wheel.deltaX) > 0.001f ? wheel.deltaX : wheel.deltaY);
                zoneScrollX = juce::jlimit(0.0f, maxZoneScrollX, zoneScrollX - dx * 60.0f);
                repaint();
                return;
            }
        }
        if (micStripBounds.contains(e.position))
        {
            const float dx = (std::abs(wheel.deltaX) > 0.001f ? wheel.deltaX : wheel.deltaY);
            micStripScrollX = std::max(0.0f, micStripScrollX - dx * 60.0f);
            repaint();
            return;
        }
        if (miniMixerBounds.contains(e.position))
        {
            const float dx = (std::abs(wheel.deltaX) > 0.001f ? wheel.deltaX : wheel.deltaY);
            miniMixerScrollX = std::max(0.0f, miniMixerScrollX - dx * 60.0f);
            repaint();
            return;
        }
        if (hitMicListBounds.contains(e.position))
        {
            hitMicListScrollY -= wheel.deltaY * 45.0f;
            repaint();
            return;
        }
        if (matrixAreaBounds.contains(e.position))
        {
            matrixScrollY -= wheel.deltaY * 55.0f;
            repaint();
            return;
        }
    }
    else if (activeTab == StudioTab::stage && selectedPieceIdx >= 0
             && selectedPieceIdx < static_cast<int>(project.pieces.size()))
    {
        auto &piece = project.pieces[static_cast<size_t>(selectedPieceIdx)];
        if (canvasViewportBounds.contains(e.position) || pillNormW.contains(e.position))
        {
            piece.normW = juce::jlimit(64.0f, 420.0f, piece.normW + wheel.deltaY * 26.0f);
            computeCanvasPieceBounds();
            repaint();
        }
    }
}

bool GlorpKitEditorComponent::keyPressed(const juce::KeyPress &key)
{
    if (key.getModifiers().isCommandDown() || key.getModifiers().isCtrlDown())
    {
        if (key.isKeyCurrentlyDown('z') || key.isKeyCurrentlyDown('Z'))
        {
            if (key.getModifiers().isShiftDown())
                redo();
            else
                undo();
            return true;
        }
        if (key.isKeyCurrentlyDown('y') || key.isKeyCurrentlyDown('Y'))
        {
            redo();
            return true;
        }
        if (key.isKeyCurrentlyDown('s') || key.isKeyCurrentlyDown('S'))
        {
            promptSaveWorkspaceProject();
            return true;
        }
    }
    if (key == juce::KeyPress::spaceKey)
    {
        triggerAuditionForZone(selectedPieceIdx, selectedZoneIdx);
        return true;
    }
    return false;
}

//==============================================================================
// File Drag & Drop (Supports dropping onto specific Mic Drop Lanes OR full Smart Folder Import!)
//==============================================================================
bool GlorpKitEditorComponent::isInterestedInFileDrag(const juce::StringArray &files)
{
    for (const auto &f : files)
    {
        juce::File file(f);
        if (file.isDirectory())
            return true;
        if (f.endsWithIgnoreCase(".wav") || f.endsWithIgnoreCase(".flac") || f.endsWithIgnoreCase(".ogg")
            || f.endsWithIgnoreCase(".png") || f.endsWithIgnoreCase(".ora") || f.endsWithIgnoreCase(".glorpkit")
            || f.endsWithIgnoreCase(".glorpproj") || f.endsWithIgnoreCase(".xml"))
            return true;
    }
    return false;
}

void GlorpKitEditorComponent::filesDropped(const juce::StringArray &files, int x, int y)
{
    if (files.isEmpty())
        return;

    const juce::Point<float> dropPt(static_cast<float>(x), static_cast<float>(y));

    // Check if user dropped directly onto a specific Mic Drop Lane in SAMPLES tab!
    std::string droppedOnMic;
    if (activeTab == StudioTab::samples)
    {
        for (const auto &ml : micDropLaneHits)
        {
            if (ml.micId != "*" && ml.bounds.contains(dropPt))
            {
                droppedOnMic = ml.micId;
                break;
            }
        }
    }

    // If user dropped a single directory anywhere OTHER than a specific mic lane -> open Smart Folder Import!
    if (files.size() == 1 && droppedOnMic.empty())
    {
        juce::File single(files[0]);
        if (single.isDirectory())
        {
            auto subAudio = single.findChildFiles(juce::File::findFiles, true, "*.wav;*.flac;*.ogg");
            if (!subAudio.isEmpty())
            {
                openSmartImportForDirectory(single);
                return;
            }
        }
        else if (single.hasFileExtension(".ora"))
        {
            importOpenRasterFile(single);
            return;
        }
        else if (single.hasFileExtension(".glorpproj") || single.hasFileExtension(".glorpkit")
                 || single.hasFileExtension(".xml"))
        {
            openKitFile(single);
            return;
        }
    }

    juce::Array<juce::File> pngFiles;
    juce::Array<juce::File> audioFiles;
    for (const auto &rawPath : files)
    {
        juce::File f(rawPath);
        if (!f.exists())
            continue;
        if (f.isDirectory())
        {
            audioFiles.addArray(f.findChildFiles(juce::File::findFiles, true, "*.wav;*.flac;*.ogg"));
            pngFiles.addArray(f.findChildFiles(juce::File::findFiles, true, "*.png"));
        }
        else if (f.hasFileExtension(".png"))
            pngFiles.add(f);
        else if (f.hasFileExtension(".wav") || f.hasFileExtension(".flac") || f.hasFileExtension(".ogg"))
            audioFiles.add(f);
    }

    if (!pngFiles.isEmpty())
        importPngAssets(pngFiles);

    if (!audioFiles.isEmpty() && selectedPieceIdx >= 0)
    {
        const std::string targetMic =
            !droppedOnMic.empty() ? droppedOnMic : ((activeMicFilter != "*") ? activeMicFilter : targetImportMic);
        std::vector<std::string> wavPaths;
        for (const auto &af : audioFiles)
            wavPaths.push_back(af.getFullPathName().toStdString());

        pushUndoState("Drop Audio Samples");
        const int count = project.importAudioFilesIntoZone(selectedPieceIdx, selectedZoneIdx, wavPaths, targetMic);
        reloadActiveZoneIntoEngine();
        showStatusToast("Merged " + juce::String(count) + " WAV(s) into mic [" + juce::String(targetMic) + "]");
    }
}

//==============================================================================
// Audio & MIDI Callbacks
//==============================================================================
void GlorpKitEditorComponent::audioDeviceIOCallbackWithContext(const float *const *,
                                                               int,
                                                               float *const *outputChannelData,
                                                               int numOutputChannels,
                                                               int numSamples,
                                                               const juce::AudioIODeviceCallbackContext &)
{
    for (int ch = 0; ch < numOutputChannels; ++ch)
        if (outputChannelData[ch] != nullptr)
            juce::FloatVectorOperations::clear(outputChannelData[ch], numSamples);

    if (numOutputChannels < 1 || outputChannelData[0] == nullptr)
        return;

    sampler.render(outputChannelData, numOutputChannels, numSamples);

    if (synthVoice.active)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            if (synthVoice.env < 0.001f)
            {
                synthVoice.active = false;
                break;
            }
            const float tone = std::sin(synthVoice.phase);
            const float noise = (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f;
            synthVoice.filterState += 0.45f * (noise - synthVoice.filterState);
            const float smp = ((1.0f - synthVoice.noiseMix) * tone + synthVoice.noiseMix * synthVoice.filterState)
                              * synthVoice.env * 0.45f;
            outputChannelData[0][i] += smp;
            if (numOutputChannels > 1 && outputChannelData[1] != nullptr)
                outputChannelData[1][i] += smp;

            synthVoice.phase += synthVoice.freq * (juce::MathConstants<float>::twoPi / 44100.0f);
            if (synthVoice.phase > juce::MathConstants<float>::twoPi)
                synthVoice.phase -= juce::MathConstants<float>::twoPi;
            synthVoice.freq = std::max(25.0f, synthVoice.freq * synthVoice.freqDecay);
            synthVoice.env *= synthVoice.envDecay;
        }
    }
}

void GlorpKitEditorComponent::audioDeviceAboutToStart(juce::AudioIODevice *device)
{
    if (device != nullptr)
        sampler.setSampleRateAndBlock(device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
}

void GlorpKitEditorComponent::audioDeviceStopped()
{
}

void GlorpKitEditorComponent::handleIncomingMidiMessage(juce::MidiInput *, const juce::MidiMessage &message)
{
    if (!message.isNoteOn())
        return;
    const int note = message.getNoteNumber();
    const float vel = message.getFloatVelocity();

    juce::MessageManager::callAsync(
        [this, note, vel]()
        {
            if (midiLearnArmed && selectedPieceIdx >= 0 && selectedPieceIdx < static_cast<int>(project.pieces.size()))
            {
                auto &p = project.pieces[static_cast<size_t>(selectedPieceIdx)];
                if (selectedZoneIdx >= 0 && selectedZoneIdx < static_cast<int>(p.zones.size()))
                {
                    pushUndoState(midiLearnAddMode ? "Add Zone MIDI Note" : "Learn Zone MIDI Note");
                    if (midiLearnAddMode)
                        p.zones[static_cast<size_t>(selectedZoneIdx)].addMidiNote(note);
                    else
                        p.zones[static_cast<size_t>(selectedZoneIdx)].replacePrimaryMidiNote(note);
                    midiLearnArmed = false;
                    midiLearnAddMode = false;
                    showStatusToast("Mapped " + shortMidiNote(note) + " to "
                                    + juce::String(p.zones[static_cast<size_t>(selectedZoneIdx)].name));
                    repaint();
                    return;
                }
            }

            for (size_t pi = 0; pi < project.pieces.size(); ++pi)
            {
                for (size_t zi = 0; zi < project.pieces[pi].zones.size(); ++zi)
                {
                    const auto notes = project.pieces[pi].zones[zi].getAllNotes();
                    if (std::find(notes.begin(), notes.end(), note) != notes.end())
                    {
                        if (!engineHasFullKit)
                            reloadProjectIntoEngine();
                        if (pi < pieceSprites.size())
                            pieceSprites[pi].flash = std::max(pieceSprites[pi].flash, vel);
                        const int sIdx = project.getSamplerIndexForZone(static_cast<int>(pi), static_cast<int>(zi));
                        if (sIdx >= 0 && sIdx < sampler.numInstruments())
                            sampler.noteOn(sIdx, vel, sampler.currentSamplePosition());
                        repaint();
                        return;
                    }
                }
            }
        });
}

void GlorpKitEditorComponent::timerCallback()
{
    bool dirty = false;
    for (auto &sp : pieceSprites)
    {
        if (sp.flash > 0.005f)
        {
            sp.flash *= 0.80f;
            if (sp.flash < 0.01f)
                sp.flash = 0.0f;
            dirty = true;
        }
    }
    if (statusBannerAlpha > 0.0f)
    {
        statusBannerAlpha = std::max(0.0f, statusBannerAlpha - 0.008f);
        dirty = true;
    }
    if (dirty)
        repaint();
}

//==============================================================================
// Dialogs & Asset Importers
//==============================================================================
void GlorpKitEditorComponent::retireOverlayAsync(std::unique_ptr<juce::Component> overlay)
{
    if (overlay == nullptr)
        return;
    overlay->setVisible(false);
    overlay->setInterceptsMouseClicks(false, false);
    retiredOverlays.push_back(std::move(overlay));
    juce::MessageManager::callAsync(
        [safeThis = juce::Component::SafePointer<GlorpKitEditorComponent>(this)]()
        {
            if (safeThis != nullptr)
                safeThis->retiredOverlays.clear();
        });
}

void GlorpKitEditorComponent::openSmartImportForDirectory(const juce::File &dir)
{
    if (!dir.isDirectory())
        return;
    auto plan =
        SmartFolderImporter::scanDirectory(dir.getFullPathName().toStdString(), ImportFolderPattern::autoDetect);
    if (plan.rawFiles.empty())
    {
        showStatusToast("No WAV/FLAC/OGG files found in " + dir.getFileName());
        return;
    }

    if (smartImportOverlay != nullptr)
        retireOverlayAsync(std::move(smartImportOverlay));

    smartImportOverlay = std::make_unique<SmartImportOverlay>(
        std::move(plan),
        theme,
        [this](const ImportPlan &confirmedPlan, bool replaceExisting)
        {
            pushUndoState("Smart Folder Import");
            const int imported = SmartFolderImporter::applyPlanToProject(project, confirmedPlan, replaceExisting);
            retireOverlayAsync(std::move(smartImportOverlay));
            auditionMicOverrides.clear();
            rebuildPieceSprites();
            selectedPieceIdx = project.pieces.empty() ? -1 : 0;
            selectedZoneIdx = 0;
            selectedHitIdx = 0;
            if (!project.pieces.empty())
                expandedPieces.insert(project.pieces.front().id);
            selectPiece(selectedPieceIdx, false);
            if (activeTab != StudioTab::samples && selectedPieceIdx >= 0)
                reloadActiveZoneIntoEngine();
            if (micsWorkspace != nullptr && activeTab == StudioTab::mics)
                micsWorkspace->refresh();
            if (exportWorkspace != nullptr && activeTab == StudioTab::exportKit)
                exportWorkspace->syncFromProject();
            showStatusToast("Smart Import complete: " + juce::String(imported) + " audio files across "
                            + juce::String(project.pieces.size()) + " pieces & " + juce::String(project.mics.size())
                            + " mics");
            repaint();
        },
        [this]() { dismissSmartImportOverlay(); });
    addAndMakeVisible(*smartImportOverlay);
    smartImportOverlay->setBounds(getLocalBounds());
    smartImportOverlay->toFront(true);
}

void GlorpKitEditorComponent::promptSmartImportFolder()
{
    auto chooser = std::make_shared<juce::FileChooser>("Select Studio Sample Pack Root Folder", juce::File());
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                         [this, chooser](const juce::FileChooser &fc)
                         {
                             auto dir = fc.getResult();
                             if (dir.isDirectory())
                                 openSmartImportForDirectory(dir);
                         });
}

void GlorpKitEditorComponent::promptOpenAny()
{
    auto chooser = std::make_shared<juce::FileChooser>(
        "Open .glorpproj, .glorpkit, or DrumGizmo XML", juce::File(), "*.glorpproj;*.glorpkit;*.xml");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this, chooser](const juce::FileChooser &fc)
                         {
                             auto f = fc.getResult();
                             if (f.existsAsFile())
                                 openKitFile(f);
                         });
}

void GlorpKitEditorComponent::promptSaveWorkspaceProject()
{
    if (!project.projectFilePath.empty())
    {
        saveWorkspaceProjectFile(juce::File(project.projectFilePath));
        return;
    }
    juce::String defaultStem = juce::String(project.title).trim();
    if (defaultStem.isEmpty() || defaultStem == "Untitled Kit")
        defaultStem = "My_Studio_Kit";
    defaultStem = defaultStem.replaceCharacter(' ', '_');
    juce::File defFile =
        juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(defaultStem + ".glorpproj");

    auto chooser = std::make_shared<juce::FileChooser>("Save GlorpKit Studio Workspace", defFile, "*.glorpproj");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                             | juce::FileBrowserComponent::warnAboutOverwriting,
                         [this, chooser](const juce::FileChooser &fc)
                         {
                             auto f = fc.getResult();
                             if (f != juce::File())
                                 saveWorkspaceProjectFile(f.withFileExtension(".glorpproj"));
                         });
}

void GlorpKitEditorComponent::promptImportAssetsFolder()
{
    auto chooser = std::make_shared<juce::FileChooser>("Select Folder of Custom PNG Sprites", juce::File());
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                         [this, chooser](const juce::FileChooser &fc)
                         {
                             auto dir = fc.getResult();
                             if (dir.isDirectory())
                                 importAssetsFromDirectory(dir);
                         });
}

void GlorpKitEditorComponent::importAssetsFromDirectory(const juce::File &dir)
{
    if (!dir.isDirectory())
        return;
    auto pngs = dir.findChildFiles(juce::File::findFiles, false, "*.png");
    if (pngs.isEmpty())
        pngs = dir.findChildFiles(juce::File::findFiles, true, "*.png");
    if (!pngs.isEmpty())
        importPngAssets(pngs);
}

void GlorpKitEditorComponent::importPngAssets(const juce::Array<juce::File> &pngFiles)
{
    if (pngFiles.isEmpty())
        return;
    pushUndoState("Import PNG Assets");
    int count = 0;
    for (const auto &f : pngFiles)
    {
        juce::MemoryBlock mb;
        if (!f.loadFileAsData(mb) || mb.getSize() < 16)
            continue;
        std::vector<uint8_t> bytes(static_cast<const uint8_t *>(mb.getData()),
                                   static_cast<const uint8_t *>(mb.getData()) + mb.getSize());
        const std::string stem = f.getFileNameWithoutExtension().toStdString();
        const int idx = project.addPieceWithAutoLayout(stem, "", bytes);
        if (idx >= 0)
        {
            project.pieces[static_cast<size_t>(idx)].customPngFileName = f.getFileName().toStdString();
            ++count;
        }
    }
    rebuildPieceSprites();
    if (selectedPieceIdx < 0 && !project.pieces.empty())
        selectPiece(0, false);
    showStatusToast("Imported " + juce::String(count) + " custom PNG sprite(s)");
    repaint();
}

void GlorpKitEditorComponent::promptImportOpenRaster()
{
    auto chooser = std::make_shared<juce::FileChooser>("Select OpenRaster (.ora) Artwork", juce::File(), "*.ora");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this, chooser](const juce::FileChooser &fc)
                         {
                             auto f = fc.getResult();
                             if (f.existsAsFile())
                                 importOpenRasterFile(f);
                         });
}

void GlorpKitEditorComponent::importOpenRasterFile(const juce::File &file)
{
    OraDocument doc;
    juce::String err;
    if (!OpenRasterReader::read(file, doc, err))
    {
        showStatusToast("ORA import error: " + err);
        return;
    }

    if (oraOverlay != nullptr)
        retireOverlayAsync(std::move(oraOverlay));

    oraOverlay = std::make_unique<OpenRasterModalOverlay>(
        doc,
        file.getFileName(),
        project.pieces,
        theme,
        [this, file](const OraImportResult &res, const OraDocument &inDoc) { applyOpenRasterImport(file, inDoc, res); },
        [this]() { dismissOraOverlay(); });
    addAndMakeVisible(*oraOverlay);
    oraOverlay->setBounds(getLocalBounds());
    oraOverlay->toFront(true);
}

void GlorpKitEditorComponent::applyOpenRasterImport(const juce::File &file,
                                                    const OraDocument &doc,
                                                    const OraImportResult &res)
{
    pushUndoState("Import OpenRaster Artwork");
    const float docW = static_cast<float>(std::max(1, doc.canvasWidth));
    const float docH = static_cast<float>(std::max(1, doc.canvasHeight));
    const float stageScale = std::min(880.0f / docW, 620.0f / docH);

    int imported = 0;
    for (const auto &a : res.assignments)
    {
        if (a.targetAction == 0 || a.layerIndex < 0 || a.layerIndex >= static_cast<int>(doc.layers.size()))
            continue;
        const auto &layer = doc.layers[static_cast<size_t>(a.layerIndex)];
        if (layer.pngBytes.empty())
            continue;

        int pieceIdx = -1;
        if (a.targetAction == 2 && a.targetPieceIdx >= 0 && a.targetPieceIdx < static_cast<int>(project.pieces.size()))
        {
            pieceIdx = a.targetPieceIdx;
            project.pieces[static_cast<size_t>(pieceIdx)].customPngBytes = layer.pngBytes;
            project.pieces[static_cast<size_t>(pieceIdx)].customPngFileName = sanitizeId(layer.name) + ".png";
        }
        else
        {
            const std::string pName = !a.newPieceName.empty() ? a.newPieceName : layer.name;
            pieceIdx = project.addPieceWithAutoLayout(pName, "", layer.pngBytes);
            if (pieceIdx >= 0)
                project.pieces[static_cast<size_t>(pieceIdx)].customPngFileName = sanitizeId(pName) + ".png";
        }

        if (pieceIdx >= 0)
        {
            auto &p = project.pieces[static_cast<size_t>(pieceIdx)];
            if (res.applyStageCoordinates)
            {
                p.normX = (static_cast<float>(layer.x) - docW * 0.5f) * stageScale;
                p.normY = (static_cast<float>(layer.y) - docH * 0.94f) * stageScale;
                p.normW = std::max(48.0f, static_cast<float>(layer.width > 0 ? layer.width : 160) * stageScale);
            }
            p.zOrder = static_cast<int>(doc.layers.size()) - a.layerIndex;
            ++imported;
        }
    }
    project.normalizeZOrders();
    retireOverlayAsync(std::move(oraOverlay));
    rebuildPieceSprites();
    if (selectedPieceIdx < 0 && !project.pieces.empty())
        selectPiece(0, false);
    showStatusToast("Imported " + juce::String(imported) + " layer(s) from " + file.getFileName());
    repaint();
}

void GlorpKitEditorComponent::promptLoadCustomPng()
{
    if (selectedPieceIdx < 0)
        return;
    auto chooser = std::make_shared<juce::FileChooser>("Select Custom PNG Sprite", juce::File(), "*.png");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this, chooser](const juce::FileChooser &fc)
                         {
                             auto f = fc.getResult();
                             if (f.existsAsFile() && selectedPieceIdx >= 0)
                             {
                                 juce::MemoryBlock mb;
                                 if (f.loadFileAsData(mb) && mb.getSize() > 8)
                                 {
                                     pushUndoState("Load Custom PNG");
                                     auto &p = project.pieces[static_cast<size_t>(selectedPieceIdx)];
                                     p.customPngFileName = f.getFileName().toStdString();
                                     p.customPngBytes.assign(static_cast<const uint8_t *>(mb.getData()),
                                                             static_cast<const uint8_t *>(mb.getData()) + mb.getSize());
                                     rebuildPieceSprites();
                                     showStatusToast("Embedded PNG: " + f.getFileName());
                                     repaint();
                                 }
                             }
                         });
}

void GlorpKitEditorComponent::promptImportWavsForMic(const std::string &micId)
{
    if (selectedPieceIdx < 0)
        return;
    auto chooser = std::make_shared<juce::FileChooser>(
        "Select Audio Samples for Mic [" + juce::String(micId) + "]", juce::File(), "*.wav;*.flac;*.ogg");
    chooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
            | juce::FileBrowserComponent::canSelectMultipleItems,
        [this, chooser, micId](const juce::FileChooser &fc)
        {
            auto results = fc.getResults();
            std::vector<std::string> paths;
            for (const auto &f : results)
                if (f.existsAsFile())
                    paths.push_back(f.getFullPathName().toStdString());
            if (!paths.empty())
            {
                pushUndoState("Import Mic Samples");
                const int n = project.importAudioFilesIntoZone(selectedPieceIdx, selectedZoneIdx, paths, micId);
                reloadActiveZoneIntoEngine();
                showStatusToast("Merged " + juce::String(n) + " file(s) into [" + juce::String(micId) + "]");
            }
        });
}

void GlorpKitEditorComponent::promptImportWavForSpecificCell(int velLayer, int roundRobin)
{
    if (selectedPieceIdx < 0 || selectedZoneIdx < 0)
        return;
    const std::string micId = (activeMicFilter != "*") ? activeMicFilter : targetImportMic;
    auto chooser =
        std::make_shared<juce::FileChooser>("Select WAV for v" + juce::String(velLayer + 1) + " RR"
                                                + juce::String(roundRobin + 1) + " [" + juce::String(micId) + "]",
                                            juce::File(),
                                            "*.wav;*.flac;*.ogg");
    chooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, chooser, velLayer, roundRobin, micId](const juce::FileChooser &fc)
        {
            auto f = fc.getResult();
            if (f.existsAsFile() && selectedPieceIdx >= 0 && selectedZoneIdx >= 0)
            {
                pushUndoState("Assign Cell WAV");
                auto &zone =
                    project.pieces[static_cast<size_t>(selectedPieceIdx)].zones[static_cast<size_t>(selectedZoneIdx)];
                auto wavInfo = probeWavHeader(f.getFullPathName().toStdString());
                EditableMicSample ms;
                ms.mic = micId;
                ms.fileName = f.getFileName().toStdString();
                ms.sourceDiskPath = f.getFullPathName().toStdString();
                ms.wavChannels = wavInfo.valid ? wavInfo.numChannels : 1;

                EditableHit *existing = nullptr;
                for (auto &h : zone.hits)
                    if (h.velocityLayerIndex == velLayer && h.roundRobinIndex == roundRobin)
                        existing = &h;

                if (existing != nullptr)
                {
                    if (auto *pm = existing->findMicSample(micId))
                        *pm = std::move(ms);
                    else
                        existing->micSamples.push_back(std::move(ms));
                }
                else
                {
                    EditableHit nh;
                    nh.name = f.getFileNameWithoutExtension().toStdString();
                    nh.velocityLayerIndex = velLayer;
                    nh.roundRobinIndex = roundRobin;
                    const int totalVL = std::max(1, zone.numVelocityLayers);
                    nh.power =
                        0.12f + 0.88f * (static_cast<float>(velLayer) / static_cast<float>(std::max(1, totalVL - 1)));
                    nh.micSamples.push_back(std::move(ms));
                    zone.hits.push_back(std::move(nh));
                }
                reloadActiveZoneIntoEngine();
                showStatusToast("Assigned " + f.getFileName() + " to [" + juce::String(micId) + "]");
            }
        });
}

void GlorpKitEditorComponent::showMatrixCellContextMenu(const MatrixCellHit &cell)
{
    juce::PopupMenu menu;
    if (cell.hitIndex >= 0)
        menu.addItem(1, "Audition Hit");
    menu.addItem(2,
                 "Load WAV for [" + juce::String(activeMicFilter != "*" ? activeMicFilter : targetImportMic) + "]...");
    if (cell.hitIndex >= 0 && activeMicFilter != "*")
        menu.addItem(3, "Remove [" + juce::String(activeMicFilter) + "] from Cell");
    if (cell.hitIndex >= 0)
        menu.addItem(4, "Clear Entire Hit Cell");

    menu.showMenuAsync(juce::PopupMenu::Options(),
                       [this, cell](int res)
                       {
                           if (res == 1 && cell.hitIndex >= 0)
                               selectHit(cell.hitIndex, true);
                           else if (res == 2)
                               promptImportWavForSpecificCell(cell.velLayer, cell.rrIndex);
                           else if (res == 3 && cell.hitIndex >= 0 && selectedPieceIdx >= 0)
                           {
                               pushUndoState("Remove Mic from Cell");
                               auto &h = project.pieces[static_cast<size_t>(selectedPieceIdx)]
                                             .zones[static_cast<size_t>(selectedZoneIdx)]
                                             .hits[static_cast<size_t>(cell.hitIndex)];
                               h.micSamples.erase(std::remove_if(h.micSamples.begin(),
                                                                 h.micSamples.end(),
                                                                 [&](const EditableMicSample &ms)
                                                                 { return ms.mic == activeMicFilter; }),
                                                  h.micSamples.end());
                               reloadActiveZoneIntoEngine();
                           }
                           else if (res == 4 && cell.hitIndex >= 0 && selectedPieceIdx >= 0)
                           {
                               pushUndoState("Clear Hit Cell");
                               auto &hits = project.pieces[static_cast<size_t>(selectedPieceIdx)]
                                                .zones[static_cast<size_t>(selectedZoneIdx)]
                                                .hits;
                               hits.erase(hits.begin() + cell.hitIndex);
                               selectedHitIdx = std::min(selectedHitIdx, static_cast<int>(hits.size()) - 1);
                               reloadActiveZoneIntoEngine();
                           }
                       });
}

void GlorpKitEditorComponent::promptAddPiece()
{
    auto *aw = new juce::AlertWindow("Add Instrument Piece",
                                     "Enter piece name (e.g. Snare 14\", Kick 22\", China 18\"):",
                                     juce::MessageBoxIconType::NoIcon);
    aw->addTextEditor("name", "New Piece", "Piece Name:");
    aw->addButton("Add", 1, juce::KeyPress(juce::KeyPress::returnKey));
    aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    aw->enterModalState(true,
                        juce::ModalCallbackFunction::create(
                            [this, aw](int res)
                            {
                                if (res == 1)
                                {
                                    const std::string name = aw->getTextEditorContents("name").trim().toStdString();
                                    if (!name.empty())
                                    {
                                        pushUndoState("Add Piece");
                                        const int idx = project.addPieceWithAutoLayout(name);
                                        rebuildPieceSprites();
                                        selectPiece(idx, false);
                                        showStatusToast("Added piece: " + juce::String(name));
                                    }
                                }
                            }),
                        true);
}

void GlorpKitEditorComponent::promptAddZone()
{
    if (selectedPieceIdx < 0)
        return;
    auto *aw = new juce::AlertWindow("Add Articulation Zone",
                                     "Enter zone name (e.g. rimshot, sidestick, bell, edge, open):",
                                     juce::MessageBoxIconType::NoIcon);
    aw->addTextEditor("name", "rimshot", "Zone Name:");
    aw->addButton("Add", 1, juce::KeyPress(juce::KeyPress::returnKey));
    aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    aw->enterModalState(true,
                        juce::ModalCallbackFunction::create(
                            [this, aw](int res)
                            {
                                if (res == 1 && selectedPieceIdx >= 0)
                                {
                                    const std::string zname = aw->getTextEditorContents("name").trim().toStdString();
                                    if (!zname.empty())
                                    {
                                        pushUndoState("Add Zone");
                                        auto &p = project.pieces[static_cast<size_t>(selectedPieceIdx)];
                                        EditableZone z;
                                        z.name = zname;
                                        z.graphicId = p.graphicId;
                                        z.setNotesList({std::clamp(40 + static_cast<int>(p.zones.size()), 24, 108)});
                                        p.zones.push_back(std::move(z));
                                        selectZone(static_cast<int>(p.zones.size()) - 1, false);
                                    }
                                }
                            }),
                        true);
}

void GlorpKitEditorComponent::promptReassignMicForSample(int micSampleIdx)
{
    if (selectedPieceIdx < 0 || selectedZoneIdx < 0 || selectedHitIdx < 0)
        return;
    juce::PopupMenu menu;
    for (size_t i = 0; i < project.mics.size(); ++i)
        menu.addItem(static_cast<int>(i) + 1,
                     project.mics[i].title.empty() ? project.mics[i].name : project.mics[i].title);
    menu.showMenuAsync(juce::PopupMenu::Options(),
                       [this, micSampleIdx](int res)
                       {
                           if (res >= 1 && (res - 1) < static_cast<int>(project.mics.size()))
                           {
                               pushUndoState("Reassign Sample Mic");
                               auto &ms = project.pieces[static_cast<size_t>(selectedPieceIdx)]
                                              .zones[static_cast<size_t>(selectedZoneIdx)]
                                              .hits[static_cast<size_t>(selectedHitIdx)]
                                              .micSamples[static_cast<size_t>(micSampleIdx)];
                               ms.mic = project.mics[static_cast<size_t>(res - 1)].name;
                               reloadActiveZoneIntoEngine();
                           }
                       });
}

void GlorpKitEditorComponent::promptAddMicLayerToSelectedHit()
{
    if (selectedPieceIdx < 0 || selectedZoneIdx < 0 || selectedHitIdx < 0)
        return;
    auto chooser =
        std::make_shared<juce::FileChooser>("Attach WAV Mic Layer to Selected Hit", juce::File(), "*.wav;*.flac;*.ogg");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this, chooser](const juce::FileChooser &fc)
                         {
                             auto f = fc.getResult();
                             if (f.existsAsFile() && selectedPieceIdx >= 0 && selectedHitIdx >= 0)
                             {
                                 pushUndoState("Attach Mic Layer");
                                 auto &hit = project.pieces[static_cast<size_t>(selectedPieceIdx)]
                                                 .zones[static_cast<size_t>(selectedZoneIdx)]
                                                 .hits[static_cast<size_t>(selectedHitIdx)];
                                 EditableMicSample ms;
                                 ms.mic = (activeMicFilter != "*") ? activeMicFilter : targetImportMic;
                                 ms.fileName = f.getFileName().toStdString();
                                 ms.sourceDiskPath = f.getFullPathName().toStdString();
                                 auto wi = probeWavHeader(ms.sourceDiskPath);
                                 ms.wavChannels = wi.valid ? wi.numChannels : 1;
                                 hit.micSamples.push_back(std::move(ms));
                                 reloadActiveZoneIntoEngine();
                             }
                         });
}

void GlorpKitEditorComponent::deleteMicLayerFromSelectedHit(int micSampleIdx)
{
    if (selectedPieceIdx < 0 || selectedZoneIdx < 0 || selectedHitIdx < 0)
        return;
    auto &hit = project.pieces[static_cast<size_t>(selectedPieceIdx)]
                    .zones[static_cast<size_t>(selectedZoneIdx)]
                    .hits[static_cast<size_t>(selectedHitIdx)];
    if (micSampleIdx >= 0 && micSampleIdx < static_cast<int>(hit.micSamples.size()))
    {
        pushUndoState("Delete Mic Layer");
        hit.micSamples.erase(hit.micSamples.begin() + micSampleIdx);
        reloadActiveZoneIntoEngine();
    }
}

void GlorpKitEditorComponent::showAudioSettingsDialog()
{
    auto *sel = new juce::AudioDeviceSelectorComponent(deviceManager, 0, 0, 1, 2, true, false, true, false);
    sel->setSize(480, 380);
    juce::DialogWindow::LaunchOptions opts;
    opts.content.setOwned(sel);
    opts.dialogTitle = "Audio & MIDI Device Settings";
    opts.dialogBackgroundColour = theme.panel;
    opts.escapeKeyTriggersCloseButton = true;
    opts.useNativeTitleBar = true;
    opts.launchAsync();
}

void GlorpKitEditorComponent::showHitGlowColorMenu()
{
    struct Swatch
    {
        const char *name;
        const char *hex;
    };
    static const Swatch swatches[] = {{"Amber Orange", "#ff8200"},
                                      {"Electric Violet", "#6b66f5"},
                                      {"Emerald Green", "#2ecc71"},
                                      {"Cyan Pulse", "#06b6d4"},
                                      {"Crimson Red", "#ef4444"},
                                      {"Warm Gold", "#f59e0b"}};
    juce::PopupMenu menu;
    for (int i = 0; i < 6; ++i)
        menu.addItem(i + 1, swatches[i].name);
    menu.showMenuAsync(juce::PopupMenu::Options(),
                       [this](int res)
                       {
                           if (res >= 1 && res <= 6)
                               setHitGlowColourHex(swatches[res - 1].hex);
                       });
}

void GlorpKitEditorComponent::showCustomGlowColorPicker()
{
    showHitGlowColorMenu();
}

void GlorpKitEditorComponent::showBuiltinAssetMenu()
{
    static const char *sprites[] = {"kick", "snare", "hihat", "tom_1", "tom_2", "f_tom", "crash_1", "crash_2", "ride"};
    juce::PopupMenu menu;
    for (int i = 0; i < 9; ++i)
        menu.addItem(i + 1, sprites[i]);
    menu.showMenuAsync(juce::PopupMenu::Options(),
                       [this](int res)
                       {
                           if (res >= 1 && res <= 9 && selectedPieceIdx >= 0)
                           {
                               pushUndoState("Change Piece Sprite");
                               auto &p = project.pieces[static_cast<size_t>(selectedPieceIdx)];
                               p.graphicId = sprites[res - 1];
                               p.customPngBytes.clear();
                               rebuildPieceSprites();
                               repaint();
                           }
                       });
}

void GlorpKitEditorComponent::showOutputBusMenu()
{
    juce::PopupMenu menu;
    for (int b = 0; b < 16; ++b)
        menu.addItem(b + 1, "Bus #" + juce::String(b + 1));
    menu.showMenuAsync(juce::PopupMenu::Options(),
                       [this](int res)
                       {
                           if (res >= 1 && res <= 16 && selectedPieceIdx >= 0)
                           {
                               pushUndoState("Change Piece Output Bus");
                               project.pieces[static_cast<size_t>(selectedPieceIdx)].outputBus = res - 1;
                               repaint();
                           }
                       });
}

void GlorpKitEditorComponent::showChokeGroupMenu()
{
    static const char *groups[] = {"none", "hihat", "crash1", "crash2", "ride", "cymbals"};
    juce::PopupMenu menu;
    for (int i = 0; i < 6; ++i)
        menu.addItem(i + 1, groups[i]);
    menu.showMenuAsync(juce::PopupMenu::Options(),
                       [this](int res)
                       {
                           if (res >= 1 && res <= 6 && selectedPieceIdx >= 0)
                           {
                               pushUndoState("Change Choke Group");
                               project.pieces[static_cast<size_t>(selectedPieceIdx)].chokeGroup = groups[res - 1];
                               repaint();
                           }
                       });
}

void GlorpKitEditorComponent::showChokeTargetMenu()
{
    if (selectedPieceIdx < 0 || selectedZoneIdx < 0)
        return;
    juce::PopupMenu menu;
    menu.addItem(1, "None");
    menu.addSeparator();
    std::vector<std::pair<std::string, std::string>> targets;
    int id = 10;
    for (const auto &p : project.pieces)
    {
        for (const auto &z : p.zones)
        {
            targets.emplace_back(p.name + "." + z.name, z.name);
            menu.addItem(id++, p.name + " / " + z.name);
        }
    }
    menu.showMenuAsync(
        juce::PopupMenu::Options(),
        [this, targets](int res)
        {
            if (res <= 0 || selectedPieceIdx < 0)
                return;
            auto &z = project.pieces[static_cast<size_t>(selectedPieceIdx)].zones[static_cast<size_t>(selectedZoneIdx)];
            pushUndoState("Set Zone Choke Target");
            z.chokes.clear();
            if (res >= 10 && (res - 10) < static_cast<int>(targets.size()))
            {
                GlorpChokeTarget ct;
                ct.instrument = targets[static_cast<size_t>(res - 10)].first;
                ct.zone = targets[static_cast<size_t>(res - 10)].second;
                ct.chokeTimeMs = 40.0f;
                z.chokes.push_back(std::move(ct));
            }
            repaint();
        });
}

} // namespace glorp
