/*
    StudioWorkspaces.h - Modular Minimal Dark/Light workspace views for GlorpKit Studio v3.0:
      - MicsWorkspace: Shared (Kit-Wide) & Piece-Local Close Microphone Manager (Mono/Stereo, Pan, Phase, Bus)
      - ExportWorkspace: Kit Metadata, Pre-Flight Health Audit, .glorpproj Save, & Async .glorpkit Builder
*/

#pragma once

#include "../ui/Theme.h"
#include "GlorpKitProject.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace glorp
{

//==============================================================================
class MicsWorkspace : public juce::Component
{
  public:
    struct Callbacks
    {
        std::function<void(const juce::String &undoDesc)> onBeforeMutate;
        std::function<void()> onMicsChanged;
        std::function<void(const juce::String &toast)> onToast;
        std::function<int()> getSelectedPieceIndex;
    };

    MicsWorkspace(GlorpKitProject &proj, const Theme &themeIn, Callbacks cb);

    void setTheme(const Theme &t);
    void refresh();

    void paint(juce::Graphics &g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent &e) override;
    void mouseDrag(const juce::MouseEvent &e) override;
    void mouseUp(const juce::MouseEvent &e) override;
    void mouseDoubleClick(const juce::MouseEvent &e) override;
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &wheel) override;

  private:
    GlorpKitProject &project;
    Theme theme;
    Callbacks callbacks;

    juce::Rectangle<float> headerBounds;
    juce::Rectangle<float> btnAddSharedOh, btnAddSharedRoom, btnAddCloseMic, btnAutoBuses;
    juce::Rectangle<float> listViewportBounds;
    float scrollY = 0.0f;
    float totalContentH = 0.0f;

    struct MicCardHit
    {
        int micIndex = -1;
        juce::Rectangle<float> cardBounds;
        juce::Rectangle<float> nameBounds;
        juce::Rectangle<float> stereoBounds;
        juce::Rectangle<float> scopeBounds;
        juce::Rectangle<float> levelBarBounds;
        juce::Rectangle<float> panBarBounds;
        juce::Rectangle<float> phaseBounds;
        juce::Rectangle<float> busBounds;
        juce::Rectangle<float> delBounds;
    };
    std::vector<MicCardHit> micCardHits;

    int draggingMicIdx = -1;
    bool draggingLevel = false;
    bool draggingPan = false;
    juce::Rectangle<float> activeDragBar;

    void promptAddCustomMic(bool asPieceLocal);
    void promptRenameMic(int micIndex);
    void showScopeMenu(int micIndex);
    void showBusMenu(int micIndex);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MicsWorkspace)
};

//==============================================================================
class ExportWorkspace
    : public juce::Component
    , private juce::Timer
{
  public:
    struct Callbacks
    {
        std::function<void()> onMetadataChanged;
        std::function<void(int pieceIdx, int zoneIdx)> onJumpToZone;
        std::function<void()> onSaveProject;
        std::function<void()> onPickGlowColor;
        std::function<void(const juce::String &toast)> onToast;
        std::function<void()> onRelinkCompleted;
    };

    ExportWorkspace(GlorpKitProject &proj, const Theme &themeIn, Callbacks cb);
    ~ExportWorkspace() override;

    void setTheme(const Theme &t);
    void syncFromProject();
    void runAudit();
    void startBackgroundExport(const juce::File &targetFile);
    bool isExporting() const noexcept { return exporting.load(); }

    void paint(juce::Graphics &g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent &e) override;
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &wheel) override;

  private:
    void timerCallback() override;
    void promptBuildGlorpKit();
    void promptRelinkFolder();
    void showSampleRateMenu();

    GlorpKitProject &project;
    Theme theme;
    Callbacks callbacks;

    KitAuditReport auditReport;
    bool suppressCallbacks = false;

    juce::TextEditor edTitle, edAuthor, edVersion, edLicense, edDescription;
    juce::Rectangle<float> metaCardBounds, auditCardBounds, actionBarBounds;
    juce::Rectangle<float> btnSampleRate, btnGlowSwatch;
    juce::Rectangle<float> btnReAudit, btnRelinkFolder;
    juce::Rectangle<float> btnSaveProj, btnBuildKit, btnCancelBuild;
    juce::Rectangle<float> issuesListBounds;

    float issuesScrollY = 0.0f;
    struct IssueRowHit
    {
        int pieceIdx = -1;
        int zoneIdx = -1;
        juce::Rectangle<float> bounds;
    };
    std::vector<IssueRowHit> issueRowHits;

    // Async background export state
    std::thread exportThread;
    std::atomic<bool> exporting {false};
    std::atomic<bool> cancelRequested {false};
    std::atomic<bool> exportJustFinished {false};
    std::atomic<bool> exportSucceeded {false};
    mutable std::mutex progressMutex;
    ExportProgress liveProgress;
    std::string lastExportMessage;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ExportWorkspace)
};

} // namespace glorp
