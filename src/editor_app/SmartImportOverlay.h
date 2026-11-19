/*
    SmartImportOverlay.h - Interactive preview modal for SmartFolderImporter inside GlorpKit Studio.
    Lets the user inspect and tweak detected folder pattern, Shared vs Piece-Local mics,
    Stereo vs Mono detection, included pieces/zones, and Merge vs Replace before importing.
*/

#pragma once

#include "../ui/Theme.h"
#include "SmartFolderImporter.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace glorp
{

class SmartImportOverlay : public juce::Component
{
  public:
    SmartImportOverlay(ImportPlan initialPlan,
                       const Theme &themeIn,
                       std::function<void(const ImportPlan &, bool replaceExisting)> onConfirmIn,
                       std::function<void()> onCancelIn);

    void setTheme(const Theme &t);
    const ImportPlan &getPlan() const noexcept { return plan; }
    juce::Rectangle<float> getConfirmButtonBounds() const noexcept { return btnConfirm; }
    juce::Rectangle<float> getCancelButtonBounds() const noexcept { return btnCancel; }
    juce::Rectangle<float> getModeToggleButtonBounds() const noexcept { return btnModeToggle; }

    void paint(juce::Graphics &g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent &e) override;
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &wheel) override;

  private:
    ImportPlan plan;
    Theme theme;
    bool replaceExisting = false;
    bool dismissed = false;
    std::function<void(const ImportPlan &, bool replaceExisting)> onConfirm;
    std::function<void()> onCancel;

    juce::Rectangle<float> modalBounds;
    juce::Rectangle<float> patternBarBounds;
    juce::Rectangle<float> micsPaneBounds;
    juce::Rectangle<float> piecesPaneBounds;
    juce::Rectangle<float> btnCancel, btnConfirm, btnModeToggle;

    struct PatternBtnHit
    {
        ImportFolderPattern pattern;
        juce::Rectangle<float> bounds;
    };
    std::vector<PatternBtnHit> patternBtnHits;

    struct MicRowHit
    {
        int micIdx = 0;
        juce::Rectangle<float> checkBounds;
        juce::Rectangle<float> scopeBounds;
        juce::Rectangle<float> stereoBounds;
    };
    std::vector<MicRowHit> micRowHits;

    struct PieceRowHit
    {
        int pieceIdx = 0;
        int zoneIdx = -1; // -1 = piece row, >= 0 = zone row
        juce::Rectangle<float> checkBounds;
    };
    std::vector<PieceRowHit> pieceRowHits;

    float micScrollY = 0.0f;
    float pieceScrollY = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SmartImportOverlay)
};

} // namespace glorp
