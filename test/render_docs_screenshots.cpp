#include "DrumKitView.h"
#include "Editor.h"
#include "GlorpKitEditorWindow.h"
#include "MinimalInstrumentGrid.h"
#include "MixerView.h"
#include "PluginProcessor.h"
#include "Scope.h"
#include "Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <iostream>
#include <memory>
#include <vector>

namespace
{
void saveSnapshot(juce::Component &comp, const juce::File &outFile)
{
    juce::Image img(juce::Image::ARGB, comp.getWidth(), comp.getHeight(), true);
    juce::Graphics g(img);
    comp.paintEntireComponent(g, false);
    outFile.deleteFile();
    if (auto fos = std::unique_ptr<juce::FileOutputStream>(outFile.createOutputStream()))
    {
        juce::PNGImageFormat png;
        png.writeImageToStream(img, *fos);
        std::cout << "  -> Saved " << outFile.getFullPathName() << " (" << comp.getWidth() << "x" << comp.getHeight()
                  << ")\n";
    }
    else
    {
        std::cerr << "  !! Failed to write " << outFile.getFullPathName() << "\n";
    }
}

void triggerGrooveForMeters(glorp::PluginProcessor &proc, glorp::Editor &ed)
{
    auto &sampler = proc.getSampler();
    sampler.setSampleRateAndBlock(48000.0, 512);
    sampler.allNotesOff();

    // Strike Kick, Snare, Hi-Hat, Toms, Floor Tom, Cowbell, Crash, Ride so every mic strip lights up!
    const char *targets[] = {"kick", "snare", "hihat", "tom 1", "tom 2", "tom 3", "tom1", "tom2", "floor", "cowbell",
                             "crash", "ride"};
    for (const char *kw : targets)
    {
        for (int i = 0; i < sampler.numInstruments(); ++i)
        {
            if (sampler.instrumentName(i).toLowerCase().contains(kw))
            {
                const float vel = (std::string(kw) == "snare" || std::string(kw) == "kick") ? 0.95f : 0.72f;
                sampler.noteOn(i, 38, vel, sampler.currentSamplePosition());
                break;
            }
        }
    }

    // Render 4 blocks (2048 samples) to populate realistic peak/RMS meter readings across all mics
    juce::AudioBuffer<float> buf(32, 512);
    std::vector<float *> ptrs(32, nullptr);
    for (int c = 0; c < 32; ++c)
        ptrs[static_cast<size_t>(c)] = buf.getWritePointer(c);

    for (int blk = 0; blk < 4; ++blk)
        sampler.render(ptrs.data(), 32, 512);

    // Feed scope & pad grid hit animations
    ed.timerCallback();
    ed.getScope().hitReceived("Kick", glorp::KitPiece::kick, 36, 0.95f);
    ed.getScope().hitReceived("Snare", glorp::KitPiece::snare, 38, 0.92f);
    ed.getScope().hitReceived("HiHat", glorp::KitPiece::hihat, 42, 0.65f);
    ed.getScope().hitReceived("Crash 1", glorp::KitPiece::crash1, 49, 0.80f);
    ed.getKitView().triggerHitForPiece(glorp::KitPiece::snare, 0.95f);
    ed.getKitView().triggerHitForPiece(glorp::KitPiece::kick, 0.85f);
}

void assignRealisticDawBuses(glorp::Sampler &sampler)
{
    for (int m = 0; m < sampler.numMicStrips(); ++m)
    {
        const auto low = sampler.micStripTitle(m).toLowerCase();
        int bus = 0;
        if (low.contains("kick") || low.contains("sub"))
            bus = 1; // 3/4
        else if (low.contains("snare"))
            bus = 2; // 5/6
        else if (low.contains("hihat") || low.contains("hh"))
            bus = 3; // 7/8
        else if (low.contains("tom") || low.contains("floor"))
            bus = 4; // 9/10
        else if (low.contains("oh") || low.contains("overhead"))
            bus = 5; // 11/12
        else if (low.contains("room"))
            bus = 6; // 13/14
        else if (low.contains("cowbell"))
            bus = 7; // 15/16
        sampler.setMicOutputBus(m, bus);

        auto mp = sampler.getMicStripParams(m);
        mp.sendToMaster = true;
        if (low.contains("tom1") || low.contains("tom12"))
            mp.pan = -0.35f;
        else if (low.contains("tom2") || low.contains("tom13"))
            mp.pan = 0.10f;
        else if (low.contains("floor") || low.contains("tom16") || low.contains("tom18"))
            mp.pan = 0.45f;
        else if (low.contains("hihat"))
            mp.pan = -0.30f;
        else if (low.contains("bottom"))
            mp.phaseInvert = true;
        sampler.setMicStripParams(m, mp);
    }
}

void selectSnarePiece(glorp::Editor &ed)
{
    const auto &insts = ed.getLogicalInstruments();
    for (size_t i = 0; i < insts.size(); ++i)
    {
        if (insts[i].name.toLowerCase().contains("snare"))
        {
            ed.selectLogicalInstrument(static_cast<int>(i));
            return;
        }
    }
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;

    const juce::File docsDir("/home/servandoc/Documents/DEV/GlorpDrums/docs");
    const juce::File kitsDir("/home/servandoc/.glorpdrums/kits");

    const juce::File signiaKit = kitsDir.getChildFile("Premier Signia.glorpkit");
    const juce::File ludwigKit = kitsDir.getChildFile("Ludwig Black Cortex.glorpkit");
    const juce::File yamahaKit = kitsDir.getChildFile("Yamaha Absolute Hybrid.glorpkit");
    const juce::File signiaMultiMicDir("/home/servandoc/Downloads/ReaperDrummer_Premier_Signia_MultiMic");

    std::cout << "=== Rendering GlorpDrums & GlorpKit Studio v3.0 Docs Screenshots ===\n";

    // =========================================================================
    // PART 1: GlorpDrums (Premier Signia & Ludwig Black Cortex multi-mic kits)
    // =========================================================================
    {
        glorp::PluginProcessor proc;
        proc.prepareToPlay(48000.0, 512);
        glorp::Editor ed(proc);
        ed.setOpenGlEnabled(false);
        ed.applyTextScale(1.0f);
        ed.setSize(1200, 820);

        // --- Load Ludwig Black Cortex (12 pieces, 39 zones, 14 mics) ---
        if (ludwigKit.existsAsFile())
        {
            std::cout << "Loading Ludwig Black Cortex...\n";
            proc.loadKit(ludwigKit.getFullPathName());
            selectSnarePiece(ed);

            // Add two MIDI notes on Snare Center (D2 + G#3) to showcase multi-note-per-zone chips!
            const int snareSIdx = ed.getActiveSamplerIndex();
            if (snareSIdx >= 0)
            {
                proc.getMidiMap().assignNote(38, snareSIdx, true);
                proc.getMidiMap().assignNote(68, snareSIdx, true);
            }
            selectSnarePiece(ed);

            // 1. Minimal Dark Home (Pad Grid)
            ed.applyTheme(glorp::Theme::minimalDark());
            ed.setViewMode(glorp::Editor::EditorView::kitView);
            triggerGrooveForMeters(proc, ed);
            saveSnapshot(ed, docsDir.getChildFile("minimal_dark_home.png"));

            // 2. Dark (Night) Kit View
            ed.applyTheme(glorp::Theme::dark());
            ed.setViewMode(glorp::Editor::EditorView::kitView);
            triggerGrooveForMeters(proc, ed);
            saveSnapshot(ed, docsDir.getChildFile("dark_kit_view.png"));

            // 3. High Contrast Pro (Dark) Kit View
            ed.applyTheme(glorp::Theme::highContrast());
            ed.setViewMode(glorp::Editor::EditorView::kitView);
            triggerGrooveForMeters(proc, ed);
            saveSnapshot(ed, docsDir.getChildFile("high_contrast_home.png"));

            // 4. Dark Mixer Console (14 real mics — fit all strips cleanly without right-edge clipping!)
            ed.setSize(1520, 760);
            ed.applyTheme(glorp::Theme::dark());
            assignRealisticDawBuses(proc.getSampler());
            ed.setViewMode(glorp::Editor::EditorView::mixerView);
            if (auto *mv = ed.getMixerView())
                mv->refreshChannels();
            triggerGrooveForMeters(proc, ed);
            saveSnapshot(ed, docsDir.getChildFile("dark_mixer_view.png"));

            // 5. E-Drum Wizard (Minimal Dark)
            ed.setSize(1200, 820);
            ed.applyTheme(glorp::Theme::minimalDark());
            ed.setViewMode(glorp::Editor::EditorView::kitView);
            ed.openEDrumWizard();
            saveSnapshot(ed, docsDir.getChildFile("edrum_wizard_screenshot.png"));
            ed.setViewMode(glorp::Editor::EditorView::kitView);
        }

        // --- Load Premier Signia (11 pieces, 34 zones, 13 mics) ---
        if (signiaKit.existsAsFile())
        {
            std::cout << "Loading Premier Signia...\n";
            proc.loadKit(signiaKit.getFullPathName());
            ed.setSize(1200, 820);
            selectSnarePiece(ed);

            const int snareSIdx = ed.getActiveSamplerIndex();
            if (snareSIdx >= 0)
            {
                proc.getMidiMap().assignNote(38, snareSIdx, true);
                proc.getMidiMap().assignNote(68, snareSIdx, true);
            }
            selectSnarePiece(ed);

            // 6. Minimal Light Home (Pad Grid)
            ed.applyTheme(glorp::Theme::minimalLight());
            ed.setViewMode(glorp::Editor::EditorView::kitView);
            triggerGrooveForMeters(proc, ed);
            saveSnapshot(ed, docsDir.getChildFile("minimal_light_home.png"));

            // 7. Sketch (Light) Kit View
            ed.applyTheme(glorp::Theme::sketch());
            ed.setViewMode(glorp::Editor::EditorView::kitView);
            triggerGrooveForMeters(proc, ed);
            saveSnapshot(ed, docsDir.getChildFile("screenshot.png"));

            // 8. Studio Clean (Light) Kit View
            ed.applyTheme(glorp::Theme::studioClean());
            ed.setViewMode(glorp::Editor::EditorView::kitView);
            triggerGrooveForMeters(proc, ed);
            saveSnapshot(ed, docsDir.getChildFile("studio_clean_home.png"));

            // 9. Minimal Dark Mixer Console (13 real mics — Premier Signia, zero clipping!)
            ed.setSize(1420, 760);
            ed.applyTheme(glorp::Theme::minimalDark());
            assignRealisticDawBuses(proc.getSampler());
            ed.setViewMode(glorp::Editor::EditorView::mixerView);
            if (auto *mv = ed.getMixerView())
                mv->refreshChannels();
            triggerGrooveForMeters(proc, ed);
            saveSnapshot(ed, docsDir.getChildFile("minimal_dark_mixer.png"));

            // 10. Sketch (Light) Mixer Console (13 real mics!)
            ed.applyTheme(glorp::Theme::sketch());
            if (auto *mv = ed.getMixerView())
                mv->refreshChannels();
            triggerGrooveForMeters(proc, ed);
            saveSnapshot(ed, docsDir.getChildFile("mixer_view_screenshot.png"));

            // 11. Practice Suite views (Minimal Dark, Dark, Sketch)
            ed.setSize(1200, 820);
            ed.applyTheme(glorp::Theme::minimalDark());
            ed.setViewMode(glorp::Editor::EditorView::practiceView);
            saveSnapshot(ed, docsDir.getChildFile("minimal_dark_practice.png"));

            ed.applyTheme(glorp::Theme::dark());
            ed.setViewMode(glorp::Editor::EditorView::practiceView);
            saveSnapshot(ed, docsDir.getChildFile("practice_view_snapshot_dark.png"));

            ed.applyTheme(glorp::Theme::sketch());
            ed.setViewMode(glorp::Editor::EditorView::practiceView);
            saveSnapshot(ed, docsDir.getChildFile("practice_view_screenshot.png"));
        }

        proc.releaseResources();
    }

    // =========================================================================
    // PART 2: GlorpKit Studio v3.0 (Yamaha Absolute Hybrid + Premier Signia)
    // =========================================================================
    {
        glorp::GlorpKitEditorComponent studio(false);
        studio.setTutorialVisible(false, 0);
        studio.setSize(1360, 860);

        auto selectSnareInStudio = [&]()
        {
            const auto &pieces = studio.getProject().pieces;
            for (size_t i = 0; i < pieces.size(); ++i)
            {
                if (juce::String(pieces[i].name).toLowerCase().contains("snare"))
                {
                    studio.selectPiece(static_cast<int>(i), false);
                    studio.selectZone(0, false);
                    return;
                }
            }
            if (!pieces.empty())
                studio.selectPiece(0, false);
        };

        // Load Yamaha Absolute Hybrid (13 pieces, 54 zones, 16 mics!) in Studio
        if (yamahaKit.existsAsFile())
        {
            std::cout << "Loading Yamaha Absolute Hybrid in GlorpKit Studio...\n";
            studio.openKitFile(yamahaKit);
            selectSnareInStudio();

            studio.setDarkTheme(true);
            studio.setActiveTab(glorp::GlorpKitEditorComponent::StudioTab::samples);
            saveSnapshot(studio, docsDir.getChildFile("kit_editor_dark.png"));

            studio.setActiveTab(glorp::GlorpKitEditorComponent::StudioTab::mics);
            saveSnapshot(studio, docsDir.getChildFile("studio_v3_mics_dark.png"));
        }

        // Load Premier Signia in Studio for Light Samples, Stage, Export & Smart Import
        if (signiaKit.existsAsFile())
        {
            std::cout << "Loading Premier Signia in GlorpKit Studio...\n";
            studio.openKitFile(signiaKit);
            selectSnareInStudio();

            studio.setDarkTheme(false);
            studio.setActiveTab(glorp::GlorpKitEditorComponent::StudioTab::samples);
            saveSnapshot(studio, docsDir.getChildFile("kit_editor_light.png"));

            studio.setDarkTheme(true);
            studio.setActiveTab(glorp::GlorpKitEditorComponent::StudioTab::stage);
            saveSnapshot(studio, docsDir.getChildFile("studio_v3_stage_dark.png"));

            studio.setActiveTab(glorp::GlorpKitEditorComponent::StudioTab::exportKit);
            saveSnapshot(studio, docsDir.getChildFile("studio_v3_export_dark.png"));
        }

        // Smart Folder Import overlay scanning the real Premier Signia multi-mic directory!
        if (signiaMultiMicDir.isDirectory())
        {
            std::cout << "Scanning Premier Signia multi-mic folder for Smart Import preview...\n";
            studio.setDarkTheme(true);
            studio.setActiveTab(glorp::GlorpKitEditorComponent::StudioTab::samples);
            studio.openSmartImportForDirectory(signiaMultiMicDir);
            saveSnapshot(studio, docsDir.getChildFile("studio_v3_smart_import_dark.png"));
            studio.dismissSmartImportOverlay();
        }
    }

    std::cout << "=== All Docs Screenshots Rendered Successfully! ===\n";
    return 0;
}
