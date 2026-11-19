/*
    GlorpKitEditorWindow.h - GlorpKit Studio v3.0 standalone drumkit architect.
    Minimal Dark / Light 4-tab studio shell:
      - MICS    : Shared (Kit-Wide) & Piece-Local Close Microphone Manager
      - SAMPLES : Scoped Multi-Mic Drop Lanes, 32x16 Vel/RR Matrix & Live Audition Mini-Mixer
      - STAGE   : Full-width 2D Visual Kit Stage Canvas, Safe Zone, Z-Order & .PNG/.ORA Artwork
      - EXPORT  : Kit Metadata, Pre-Flight Health Audit, .glorpproj Workspace & Async .glorpkit Builder
*/

#pragma once

#include "../core/SampleCache.h"
#include "../core/Sampler.h"
#include "../ui/Theme.h"
#include "GlorpKitProject.h"
#include "OpenRasterImportDialog.h"
#include "OpenRasterReader.h"
#include "SmartFolderImporter.h"
#include "SmartImportOverlay.h"
#include "StudioWorkspaces.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace glorp
{

class GlorpKitEditorComponent
    : public juce::Component
    , public juce::FileDragAndDropTarget
    , public juce::AudioIODeviceCallback
    , public juce::MidiInputCallback
    , private juce::Timer
{
  public:
    enum class StudioTab
    {
        mics = 0,
        samples = 1,
        stage = 2,
        exportKit = 3
    };

    GlorpKitEditorComponent(bool enableAudioDevice = true);
    ~GlorpKitEditorComponent() override;

    // -- Workspace Tabs ------------------------------------------------------
    void setActiveTab(StudioTab tab);
    StudioTab getActiveTab() const noexcept { return activeTab; }

    // -- Project & State Accessors (also used by automated verification tests) --
    GlorpKitProject &getProject() noexcept { return project; }
    const GlorpKitProject &getProject() const noexcept { return project; }

    void reloadProjectIntoEngine();
    void reloadActiveZoneIntoEngine();
    bool openKitFile(const juce::File &file);
    bool saveGlorpKitFile(const juce::File &targetFile);
    bool saveWorkspaceProjectFile(const juce::File &targetFile);

    void setDarkTheme(bool dark);
    bool isDarkTheme() const noexcept { return theme.isDark; }

    void setHitGlowColourHex(const std::string &hexColor);
    juce::Colour getHitGlowColour() const noexcept { return hitGlowColour; }

    void setTutorialVisible(bool visible, int step = 0);
    bool isTutorialVisible() const noexcept { return tutorialActive; }
    int getTutorialStep() const noexcept { return tutorialStep; }
    void nextTutorialStep();
    void prevTutorialStep();

    void selectPiece(int pieceIndex, bool audition = false);
    void selectZone(int zoneIndex, bool audition = false);
    void selectHit(int hitIndex, bool audition = false);

    void setPreviewMode(bool preview)
    {
        previewKitMode = preview;
        repaint();
    }
    bool isPreviewMode() const noexcept { return previewKitMode; }

    bool isOraOverlayActive() const noexcept { return oraOverlay != nullptr && oraOverlay->isVisible(); }
    OpenRasterModalOverlay *getOraOverlay() noexcept { return oraOverlay.get(); }
    void dismissOraOverlay()
    {
        retireOverlayAsync(std::move(oraOverlay));
        repaint();
    }
    void importOpenRasterFile(const juce::File &file);

    void openSmartImportForDirectory(const juce::File &dir);
    bool isSmartImportOverlayActive() const noexcept
    {
        return smartImportOverlay != nullptr && smartImportOverlay->isVisible();
    }
    SmartImportOverlay *getSmartImportOverlay() noexcept { return smartImportOverlay.get(); }
    void dismissSmartImportOverlay()
    {
        retireOverlayAsync(std::move(smartImportOverlay));
        repaint();
    }

    // -- Undo / Redo History -------------------------------------------------
    void pushUndoState(const juce::String &actionDescription);
    void undo();
    void redo();
    bool canUndo() const noexcept { return !undoStack.empty(); }
    bool canRedo() const noexcept { return !redoStack.empty(); }

    juce::Rectangle<float> getPieceSpriteBounds(int idx) const
    {
        if (idx >= 0 && idx < static_cast<int>(pieceSprites.size()))
            return pieceSprites[static_cast<size_t>(idx)].canvasBounds;
        return {};
    }
    juce::Rectangle<float> getCanvasViewportBounds() const noexcept { return canvasViewportBounds; }
    juce::Rectangle<float> getZoneTabBarBounds() const noexcept { return zoneTabBarBounds; }
    float getZoneScrollX() const noexcept { return zoneScrollX; }
    float getMaxZoneScrollX() const noexcept { return maxZoneScrollX; }

    // -- Asset Importing -----------------------------------------------------
    void promptImportAssetsFolder();
    void importAssetsFromDirectory(const juce::File &dir);
    void importPngAssets(const juce::Array<juce::File> &pngFiles);
    void updateInspectorEditors();

    struct StageGuide
    {
        const char *id;
        const char *label;
        float normX;
        float normY;
        float normW;
        float normH;
        int zOrder;
    };
    static const std::vector<StageGuide> &getIdealStageGuides();
    static int findMatchingStageGuide(const std::string &name, const std::string &graphicId);

    struct MatrixCellHit
    {
        int hitIndex = -1;
        int velLayer = 0;
        int rrIndex = 0;
        juce::Rectangle<float> bounds;
    };

    // -- juce::Component -----------------------------------------------------
    void paint(juce::Graphics &g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent &e) override;
    void mouseDrag(const juce::MouseEvent &e) override;
    void mouseUp(const juce::MouseEvent &e) override;
    void mouseDoubleClick(const juce::MouseEvent &e) override;
    void mouseMove(const juce::MouseEvent &e) override;
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &wheel) override;
    bool keyPressed(const juce::KeyPress &key) override;

    // -- juce::FileDragAndDropTarget -----------------------------------------
    bool isInterestedInFileDrag(const juce::StringArray &files) override;
    void filesDropped(const juce::StringArray &files, int x, int y) override;

    // -- juce::AudioIODeviceCallback & MidiInputCallback ---------------------
    void audioDeviceIOCallbackWithContext(const float *const *inputChannelData,
                                          int numInputChannels,
                                          float *const *outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext &context) override;
    void audioDeviceAboutToStart(juce::AudioIODevice *device) override;
    void audioDeviceStopped() override;
    void handleIncomingMidiMessage(juce::MidiInput *source, const juce::MidiMessage &message) override;

  private:
    void timerCallback() override;

    // -- Core Model & Audio Audition Engine ----------------------------------
    GlorpKitProject project;
    Sampler sampler;
    juce::AudioDeviceManager deviceManager;
    bool audioDeviceActive = false;
    bool engineHasFullKit = false;

    Theme theme = Theme::minimalDark();
    juce::Colour hitGlowColour {0xffff8200};
    std::unique_ptr<juce::Drawable> logoDrawable;

    StudioTab activeTab = StudioTab::samples;

    // -- Modular Child Workspaces & Overlays ---------------------------------
    std::unique_ptr<MicsWorkspace> micsWorkspace;
    std::unique_ptr<ExportWorkspace> exportWorkspace;
    std::unique_ptr<OpenRasterModalOverlay> oraOverlay;
    std::unique_ptr<SmartImportOverlay> smartImportOverlay;

    // -- Selection State -----------------------------------------------------
    int selectedPieceIdx = -1;
    int selectedZoneIdx = 0;
    int selectedHitIdx = 0;
    bool midiLearnArmed = false;
    bool midiLearnAddMode = false;

    // Live Audition Mini-Mixer overrides (per mic name, survives zone reloads)
    struct AuditionMicOverride
    {
        float level = 1.0f;
        bool mute = false;
        bool solo = false;
        bool phaseInvert = false;
    };
    std::map<std::string, AuditionMicOverride> auditionMicOverrides;
    void syncAuditionOverridesToSampler();

    // -- Canvas & Sprite Cache -----------------------------------------------
    struct CachedSprite
    {
        juce::Image rawImage;
        juce::Image glowImage;
        juce::Rectangle<float> canvasBounds;
        float flash = 0.0f;
    };
    std::map<std::string, juce::Image> builtinImages;
    std::vector<CachedSprite> pieceSprites;
    std::vector<float> selectedHitWaveform;
    std::string waveformPreviewMic;

    bool snapToGrid = true;
    bool showSafeZone = true;
    bool previewKitMode = false;
    bool isDraggingCanvasPiece = false;
    bool isResizingCanvasPiece = false;
    juce::Point<float> dragStartPos;
    float dragStartX = 0.0f;
    float dragStartY = 0.0f;
    float dragStartW = 160.0f;

    juce::String statusBannerText = "Ready — Use Smart Import... to scan a studio folder, or add pieces on the left.";
    float statusBannerAlpha = 0.0f;

    // -- Guided First-Time Tutorial State ------------------------------------
    bool tutorialActive = false;
    int tutorialStep = 0;
    juce::Rectangle<float> tutorialCardBounds;
    juce::Rectangle<float> tutorialPrevBtnBounds;
    juce::Rectangle<float> tutorialNextBtnBounds;
    juce::Rectangle<float> tutorialSkipBtnBounds;

    // -- Undo / Redo History Stack -------------------------------------------
    struct HistorySnapshot
    {
        GlorpKitProject project;
        int selectedPieceIdx = -1;
        int selectedZoneIdx = -1;
        juce::String actionDescription;
    };
    std::vector<HistorySnapshot> undoStack;
    std::vector<HistorySnapshot> redoStack;
    GlorpKitProject preInteractionProject;
    bool isCapturingInteraction = false;

    // -- Layout Geometries ---------------------------------------------------
    juce::Rectangle<float> headerBounds;
    juce::Rectangle<float> tabMicsBounds, tabSamplesBounds, tabStageBounds, tabExportBounds;
    juce::Rectangle<float> btnNewKit, btnOpenKit, btnSmartImport, btnSaveProj, btnBuildKit;
    juce::Rectangle<float> btnUndo, btnRedo, btnAudioSettings, btnTour, btnThemeToggle;

    // Left Persistent Kit Tree Sidebar
    juce::Rectangle<float> leftPanelBounds;
    juce::Rectangle<float> treeViewportBounds;
    juce::Rectangle<float> btnAddPiece, btnDupPiece, btnDelPiece;
    juce::TextEditor pieceFilterEditor;
    std::set<std::string> expandedPieces;
    float treeScrollY = 0.0f;
    float treeContentH = 0.0f;

    struct TreeRowHit
    {
        int pieceIndex = -1;
        int zoneIndex = -1; // -1 = piece row, >=0 = zone row
        juce::Rectangle<float> rowBounds;
        juce::Rectangle<float> expandBounds;
        juce::Rectangle<float> visBounds;
        juce::Rectangle<float> upBounds;
        juce::Rectangle<float> downBounds;
        juce::Rectangle<float> hitBounds;
    };
    std::vector<TreeRowHit> treeRowHits;

    // Main Content Area (right of Left Sidebar)
    juce::Rectangle<float> mainAreaBounds;

    // -- SAMPLES WORKSPACE GEOMETRY ------------------------------------------
    juce::Rectangle<float> samplesMainBounds;
    juce::Rectangle<float> samplesRightBounds;
    juce::Rectangle<float> zoneHeaderBounds;
    juce::Rectangle<float> micStripBounds;
    juce::Rectangle<float> matrixAreaBounds;
    juce::Rectangle<float> miniMixerBounds;

    juce::Rectangle<float> zoneTabBarBounds, btnZoneScrollLeft, btnZoneScrollRight;
    juce::Rectangle<float> btnAddZone, btnDeleteZone;
    juce::Rectangle<float> btnVelDown, pillVelCount, btnVelUp;
    juce::Rectangle<float> btnRrDown, pillRrCount, btnRrUp;
    juce::Rectangle<float> btnAutoPower, btnImportZoneWavs, btnImportZoneFolder;
    float zoneScrollX = 0.0f;
    float maxZoneScrollX = 0.0f;
    float matrixScrollY = 0.0f;

    // Active mic filter ("*" = ALL MICS view; otherwise a specific mic ID)
    std::string activeMicFilter = "*";
    std::string targetImportMic = "close";
    float micStripScrollX = 0.0f;

    struct MicDropLaneHit
    {
        std::string micId; // "*" for ALL MICS
        juce::Rectangle<float> bounds;
        juce::Rectangle<float> addBtnBounds;
    };
    std::vector<MicDropLaneHit> micDropLaneHits;

    struct ZoneTabHit
    {
        int zoneIndex = -1;
        juce::Rectangle<float> bounds;
    };
    std::vector<ZoneTabHit> zoneTabHits;
    std::vector<MatrixCellHit> matrixCellHits;

    bool isDraggingMatrixHit = false;
    bool isPotentialMatrixDrag = false;
    int dragMatrixHitIdx = -1;
    int dragMatrixSourceVel = -1;
    int dragMatrixSourceRr = -1;
    juce::Point<float> dragMatrixMousePos;
    juce::Point<float> dragMatrixStartPos;

    // Samples Right Inspector: Zone Notes + Hit Waveform + Scrollable Mic Layers
    juce::Rectangle<float> zoneNotesCardBounds;
    juce::Rectangle<float> hitInspectorCardBounds;
    juce::Rectangle<float> btnMidiLearn, btnMidiAddNote, btnChokeTarget;
    struct NoteChipHit
    {
        int midiNote = -1;
        juce::Rectangle<float> bounds;
    };
    std::vector<NoteChipHit> noteChipHits;

    juce::Rectangle<float> btnPlaySample, waveformPreviewBounds, btnAddMicLayer;
    juce::Rectangle<float> hitMicListBounds;
    float hitMicListScrollY = 0.0f;
    struct MicAssignRowHit
    {
        int micSampleIdx = -1;
        std::string micName;
        juce::Rectangle<float> bounds;
        juce::Rectangle<float> badgeBounds;
        juce::Rectangle<float> delBounds;
    };
    std::vector<MicAssignRowHit> micAssignHits;

    // Live Audition Mini-Mixer Strip
    float miniMixerScrollX = 0.0f;
    struct MiniMixerStripHit
    {
        std::string micId;
        juce::Rectangle<float> stripBounds;
        juce::Rectangle<float> soloBounds;
        juce::Rectangle<float> muteBounds;
        juce::Rectangle<float> phaseBounds;
        juce::Rectangle<float> faderBounds;
    };
    std::vector<MiniMixerStripHit> miniMixerHits;
    std::string draggingMiniMixerMic;
    juce::Rectangle<float> draggingMiniMixerTrack;

    // -- STAGE WORKSPACE GEOMETRY --------------------------------------------
    juce::Rectangle<float> canvasPanelBounds;
    juce::Rectangle<float> canvasViewportBounds;
    juce::Rectangle<float> stageInspectorBounds;
    juce::Rectangle<float> btnSnapGrid, btnSafeZone, btnPreviewKit, btnBringFront, btnSendBack, btnResetLayout;
    juce::Rectangle<float> btnStageImportOra, btnStageImportPngs, btnGlowColor;
    juce::Rectangle<float> btnBlankAddPiece, btnBlankSmartImport, btnBlankImportOra;
    juce::Rectangle<float> btnLoadCustomPng, btnBuiltinAsset, btnOutputBus, btnChokeGroup;
    juce::Rectangle<float> pillNormX, pillNormY, pillNormW, pillZOrder;

    // Inline TextEditors (shown only on relevant tabs)
    juce::TextEditor pieceNameEditor;
    juce::TextEditor pieceIdEditor;
    juce::TextEditor zoneNameEditor;
    bool suppressEditorCallbacks = false;

    // -- Synth Audition Fallback (when zone has no audio files yet) ----------
    struct AuditionSynthVoice
    {
        bool active = false;
        float phase = 0.0f;
        float freq = 120.0f;
        float freqDecay = 0.992f;
        float env = 0.0f;
        float envDecay = 0.994f;
        float noiseMix = 0.0f;
        float filterState = 0.0f;
    } synthVoice;
    void startAuditionSynth(int pieceIdx, float velocity);

    // -- Dialogs & Helpers ---------------------------------------------------
    void loadBuiltinSprites();
    void rebuildPieceSprites();
    void computeCanvasPieceBounds();
    void rebuildSelectedHitWaveform();
    int canvasPieceAt(juce::Point<float> pt) const;
    void triggerAuditionForPiece(int pieceIdx);
    void triggerAuditionForZone(int pieceIdx, int zoneIdx);
    void showStatusToast(const juce::String &text);
    void loadFirstTimeTutorialPreference();
    void saveFirstTimeTutorialPreference(bool completed);
    void updateChildVisibility();
    void retireOverlayAsync(std::unique_ptr<juce::Component> overlay);
    std::vector<std::unique_ptr<juce::Component>> retiredOverlays;

    void showAudioSettingsDialog();
    void promptOpenAny();
    void promptSaveWorkspaceProject();
    void promptSmartImportFolder();
    void promptImportOpenRaster();
    void applyOpenRasterImport(const juce::File &file, const OraDocument &doc, const OraImportResult &res);
    void promptLoadCustomPng();
    void promptImportWavsForMic(const std::string &micId);
    void promptImportWavForSpecificCell(int velLayer, int roundRobin);
    void showMatrixCellContextMenu(const MatrixCellHit &cell);
    void showHitGlowColorMenu();
    void showCustomGlowColorPicker();
    void showBuiltinAssetMenu();
    void showOutputBusMenu();
    void showChokeGroupMenu();
    void showChokeTargetMenu();
    void promptAddZone();
    void promptReassignMicForSample(int micSampleIdx);
    void promptAddMicLayerToSelectedHit();
    void deleteMicLayerFromSelectedHit(int micSampleIdx);
    void promptAddPiece();

    // -- Painting Helpers ----------------------------------------------------
    void paintHeader(juce::Graphics &g);
    void paintLeftKitTree(juce::Graphics &g);
    void paintSamplesWorkspace(juce::Graphics &g);
    void paintStageWorkspace(juce::Graphics &g);
    void paintGuidedTutorialOverlay(juce::Graphics &g);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GlorpKitEditorComponent)
};

} // namespace glorp
