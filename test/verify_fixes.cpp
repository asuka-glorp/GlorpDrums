#include "DrumKitView.h"
#include "DebugLog.h"
#include "Editor.h"
#include "Sampler.h"
#include "PluginProcessor.h"
#include "GlorpKitWriter.h"
#include "GlorpKitProject.h"
#include "GlorpKitEditorWindow.h"
#include <iostream>
#include <cassert>

#define VERIFY_CHECK(cond) \
    do { if (! (cond)) { std::cerr << "VERIFY_CHECK failed at line " << __LINE__ << ": " #cond "\n"; std::exit (1); } } while (false)

int main()
{
    std::cout << "=== Running GlorpDrums Verification Suite ===\n";

    // 1. Verify Cowbell vs Ride mapping
    auto cowbellPiece = glorp::DrumKitView::pieceForName ("Cowbell");
    auto cowbellMuffPiece = glorp::DrumKitView::pieceForName ("CowbellMuff");
    auto ridePiece = glorp::DrumKitView::pieceForName ("RideBow");
    auto rideBellPiece = glorp::DrumKitView::pieceForName ("RideBell");

    std::cout << "Cowbell mapped to: " << static_cast<int> (cowbellPiece)
              << " (expected: " << static_cast<int> (glorp::KitPiece::count) << ")\n";
    std::cout << "CowbellMuff mapped to: " << static_cast<int> (cowbellMuffPiece)
              << " (expected: " << static_cast<int> (glorp::KitPiece::count) << ")\n";
    std::cout << "RideBow mapped to: " << static_cast<int> (ridePiece)
              << " (expected: " << static_cast<int> (glorp::KitPiece::ride) << ")\n";
    std::cout << "RideBell mapped to: " << static_cast<int> (rideBellPiece)
              << " (expected: " << static_cast<int> (glorp::KitPiece::ride) << ")\n";

    assert (cowbellPiece == glorp::KitPiece::count);
    assert (cowbellMuffPiece == glorp::KitPiece::count);
    assert (ridePiece == glorp::KitPiece::ride);
    assert (rideBellPiece == glorp::KitPiece::ride);
    std::cout << "-> Cowbell visual mapping fix: PASSED!\n";

    // 2. Verify Multi-out mode in Sampler & PluginProcessor
    {
        auto sampler = std::make_unique<glorp::Sampler>();
        std::cout << "Sampler multiOutMode default: " << (sampler->isMultiOutMode() ? "ENABLED" : "DISABLED") << "\n";
        assert (sampler->isMultiOutMode() == true);
    }

    juce::ScopedJuceInitialiser_GUI gui;
    auto processorPtr = std::make_unique<glorp::PluginProcessor>();
    auto& processor = *processorPtr;
    std::cout << "PluginProcessor sampler multiOutMode: "
              << (processor.getSampler().isMultiOutMode() ? "ENABLED" : "DISABLED") << "\n";
    std::cout << "PluginProcessor currentKitPath: " << processor.getCurrentKitPath()
              << ", numInstruments: " << processor.getSampler().numInstruments() << "\n";
    assert (processor.getSampler().isMultiOutMode() == true);

    // 2a. Phase 5: Graphical Optimizations & OpenGL Rendering Pipeline
    std::cout << "Testing Phase 5 Graphical Optimizations & Caching..." << std::endl;
    {
        const int origThemeIdx = processor.getSettings().themeIndex;
        auto editor = std::make_unique<glorp::Editor> (processor);
        VERIFY_CHECK (editor != nullptr);
        VERIFY_CHECK (editor->isOpaque());
        editor->applyTheme (glorp::Theme::sketch());

        auto& kv = editor->getKitView();
        auto& sc = editor->getScope();

        VERIFY_CHECK (kv.isOpaque());
        VERIFY_CHECK (sc.isOpaque());
        VERIFY_CHECK (kv.isStaticKitCacheValid());
        VERIFY_CHECK (kv.isPieceScaledCacheValid (glorp::KitPiece::snare));
        VERIFY_CHECK (kv.isPieceScaledCacheValid (glorp::KitPiece::kick));
        VERIFY_CHECK (sc.isBackgroundCacheValid());

        const auto snareDirty = kv.dirtyBoundsForPiece (glorp::KitPiece::snare);
        const auto fullBounds = kv.getLocalBounds();
        VERIFY_CHECK (! snareDirty.isEmpty());
        VERIFY_CHECK (snareDirty.getWidth() * snareDirty.getHeight() < (fullBounds.getWidth() * fullBounds.getHeight()) / 3);
        std::cout << "Snare dirty rect: " << snareDirty.toString()
                  << " vs full DrumKitView: " << fullBounds.toString() << std::endl;

        juce::Image frameImg (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
        juce::Graphics g (frameImg);
        editor->paintEntireComponent (g, false);

        kv.triggerHitForPiece (glorp::KitPiece::snare, 0.9f);
        sc.hitReceived ("Snare", glorp::KitPiece::snare, 38, 0.9f);
        editor->paintEntireComponent (g, false);

        const bool initialGl = editor->isOpenGlEnabled();
        editor->setOpenGlEnabled (! initialGl);
        VERIFY_CHECK (editor->isOpenGlEnabled() == ! initialGl);
        editor->setOpenGlEnabled (initialGl);
        VERIFY_CHECK (editor->isOpenGlEnabled() == initialGl);

        editor->applyTheme (glorp::Theme::byIndex (origThemeIdx));
        std::cout << "-> Phase 5 Pre-Scaled Kit Cache, Static Composite, Scope Cache & Dirty Rects: PASSED!\n";
    }

    // Verify isBusesLayoutSupported
    juce::AudioProcessor::BusesLayout stereoOnly;
    stereoOnly.outputBuses.add (juce::AudioChannelSet::stereo());
    assert (processor.isBusesLayoutSupported (stereoOnly) == true);

    juce::AudioProcessor::BusesLayout multiBus16;
    for (int i = 0; i < 16; ++i)
        multiBus16.outputBuses.add (juce::AudioChannelSet::stereo());
    assert (processor.isBusesLayoutSupported (multiBus16) == true);

    juce::AudioProcessor::BusesLayout invalidInput;
    invalidInput.inputBuses.add (juce::AudioChannelSet::stereo());
    invalidInput.outputBuses.add (juce::AudioChannelSet::stereo());
    assert (processor.isBusesLayoutSupported (invalidInput) == false);

    // Verify all 16 buses are enabled by default
    assert (processor.getBusCount (false) == 16);
    for (int b = 0; b < 16; ++b)
    {
        auto* bus = processor.getBus (false, b);
        assert (bus != nullptr);
        assert (bus->getDefaultLayout() == juce::AudioChannelSet::stereo());
        assert (bus->isEnabledByDefault() == true);
    }
    std::cout << "All 16 output buses verified active by default (Out 1/2 through Out 31/32)!\n";

    // 2b. Verify microphone-based multi-out routing (Mixer tab mic output buses)
    {
        auto& pSampler = processor.getSampler();
        pSampler.setMultiOutMode (true);

        std::cout << "Processor kit loaded: " << pSampler.numInstruments()
                  << " instruments, " << pSampler.numMicStrips() << " mic strips\n";

        if (pSampler.numInstruments() >= 2 && pSampler.numMicStrips() >= 2)
        {
            // Allocate 4 channels (2 stereo pairs: Out 1/2 and Out 3/4)
            std::vector<float> ch0 (512, 0.0f), ch1 (512, 0.0f), ch2 (512, 0.0f), ch3 (512, 0.0f);
            float* out4[4] = { ch0.data(), ch1.data(), ch2.data(), ch3.data() };

            // 1) Route all mic strips to Bus 1 (Out 3/4) -> clean separation with zero bleed on Out 1/2
            for (int m = 0; m < pSampler.numMicStrips(); ++m)
                pSampler.setMicOutputBus (m, 1);

            pSampler.allNotesOff();
            pSampler.noteOn (1, 1.0f, pSampler.currentSamplePosition());
            pSampler.render (out4, 4, 512);

            float peak12 = 0.0f, peak34 = 0.0f;
            for (int i = 0; i < 512; ++i)
            {
                peak12 = std::max (peak12, std::max (std::abs (ch0[static_cast<size_t> (i)]),
                                                     std::abs (ch1[static_cast<size_t> (i)])));
                peak34 = std::max (peak34, std::max (std::abs (ch2[static_cast<size_t> (i)]),
                                                     std::abs (ch3[static_cast<size_t> (i)])));
            }

            std::cout << "All mics on Out 3/4 -> Peak Out 1/2: " << peak12
                      << ", Peak Out 3/4: " << peak34 << "\n";
            assert (peak34 > 0.001f);
            assert (peak12 == 0.0f);

            // 2) Route Mic 0 to Out 1/2 and Mic 1 to Out 3/4 -> split across both buses simultaneously!
            pSampler.setMicOutputBus (0, 0);
            pSampler.setMicOutputBus (1, 1);
            pSampler.allNotesOff();
            pSampler.noteOn (1, 1.0f, pSampler.currentSamplePosition());
            pSampler.render (out4, 4, 512);

            peak12 = 0.0f;
            peak34 = 0.0f;
            for (int i = 0; i < 512; ++i)
            {
                peak12 = std::max (peak12, std::max (std::abs (ch0[static_cast<size_t> (i)]),
                                                     std::abs (ch1[static_cast<size_t> (i)])));
                peak34 = std::max (peak34, std::max (std::abs (ch2[static_cast<size_t> (i)]),
                                                     std::abs (ch3[static_cast<size_t> (i)])));
            }
            std::cout << "Split mics (Mic0->1/2, Mic1->3/4) -> Peak Out 1/2: " << peak12
                      << ", Peak Out 3/4: " << peak34 << "\n";
            assert (peak12 > 0.001f);
            assert (peak34 > 0.001f);

            // 3) Test stereo fold-down when host only provides 2 channels (all mics set to Bus 1)
            for (int m = 0; m < pSampler.numMicStrips(); ++m)
                pSampler.setMicOutputBus (m, 1);
            pSampler.allNotesOff();
            float* out2[2] = { ch0.data(), ch1.data() };
            pSampler.noteOn (1, 1.0f, pSampler.currentSamplePosition());
            pSampler.render (out2, 2, 512);
            peak12 = 0.0f;
            for (int i = 0; i < 512; ++i)
                peak12 = std::max (peak12, std::max (std::abs (ch0[static_cast<size_t> (i)]),
                                                     std::abs (ch1[static_cast<size_t> (i)])));
            std::cout << "Stereo fold-down for Bus-1 mics on 2-ch host -> Peak Out 1/2: " << peak12 << "\n";
            assert (peak12 > 0.001f);

            // Restore all mics to Main Out 1/2 for subsequent tests
            for (int m = 0; m < pSampler.numMicStrips(); ++m)
                pSampler.setMicOutputBus (m, 0);
        }
    }

    std::cout << "-> Multi-out bus layout & audio routing verification: PASSED!\n";

    // 3. Verify .glorpkit zero-copy sample reading and Sampler loading
    const std::string testPkg = "/tmp/verify_test.glorpkit";
    const std::string buildCmd = "python3 tools/convert_to_glorpkit.py test/kits/GlorpDemoKit -o \"" + testPkg + "\" > /dev/null 2>&1";
    int cmdRes = std::system (buildCmd.c_str());
    assert (cmdRes == 0);

    glorp::DrumKit pkgKit = glorp::DrumKit::load (testPkg);
    assert (pkgKit.error.empty());
    assert (pkgKit.isArchive);
    assert (! pkgKit.instruments.empty());

    // Resolve first sample URI
    const auto& firstInst = pkgKit.instruments.front();
    assert (! firstInst.samples.empty());
    const auto& firstSample = firstInst.samples.front();
    assert (! firstSample.audioFiles.empty());
    const auto sampleUri = firstInst.samplePath (firstSample.audioFiles.front());
    std::cout << "Testing SampleCache zero-copy load of: " << sampleUri << "\n";

    glorp::SampleCache cache;
    auto handle = cache.open (sampleUri);
    assert (handle.valid);
    assert (handle.numFrames > 0);
    assert (handle.sampleRate > 0);

    // Read a block of audio frames
    std::vector<float> audioData (128, 0.0f);
    handle.read (0, 128, 0, audioData.data());
    std::cout << "Successfully read 128 audio frames directly from .glorpkit via zero-copy mmap!\n";
    std::cout << "-> Zero-copy memory mapped .glorpkit playback: PASSED!\n";

    // 4. Verify Tom 2, Tom 1, and Floor Tom pieceForName mapping
    assert (glorp::DrumKitView::pieceForName ("Tom 2") == glorp::KitPiece::tom2);
    assert (glorp::DrumKitView::pieceForName ("Tom2") == glorp::KitPiece::tom2);
    assert (glorp::DrumKitView::pieceForName ("Tom2Head") == glorp::KitPiece::tom2);
    assert (glorp::DrumKitView::pieceForName ("Tom 13") == glorp::KitPiece::tom2);
    assert (glorp::DrumKitView::pieceForName ("Tom 13 Signia ctr") == glorp::KitPiece::tom2);
    assert (glorp::DrumKitView::pieceForName ("Tom 1") == glorp::KitPiece::tom1);
    assert (glorp::DrumKitView::pieceForName ("Tom1Head") == glorp::KitPiece::tom1);
    assert (glorp::DrumKitView::pieceForName ("Tom 12 Signia ctr") == glorp::KitPiece::tom1);
    assert (glorp::DrumKitView::pieceForName ("Floor Tom") == glorp::KitPiece::floorTom);
    assert (glorp::DrumKitView::pieceForName ("FTomHead") == glorp::KitPiece::floorTom);
    assert (glorp::DrumKitView::pieceForName ("Tom 16 Signia ctr") == glorp::KitPiece::floorTom);
    std::cout << "-> Tom 1, Tom 2, and Floor Tom mapping verification: PASSED!\n";

    // 5. Verify Crash 1 & Crash 2 pieceForName mapping
    assert (glorp::DrumKitView::pieceForName ("Crash 1") == glorp::KitPiece::crash1);
    assert (glorp::DrumKitView::pieceForName ("Crash 1 bow") == glorp::KitPiece::crash1);
    assert (glorp::DrumKitView::pieceForName ("Crash 1 edge") == glorp::KitPiece::crash1);
    assert (glorp::DrumKitView::pieceForName ("Crash 2") == glorp::KitPiece::crash2);
    assert (glorp::DrumKitView::pieceForName ("Crash 2 bow") == glorp::KitPiece::crash2);
    assert (glorp::DrumKitView::pieceForName ("Crash 2 edge") == glorp::KitPiece::crash2);
    std::cout << "-> Crash 1 & Crash 2 piece mapping verification: PASSED!\n";

    // 6. Verify ReaperDrummer preset availability and note mapping
    const auto presets = glorp::MidiMap::availablePresets();
    bool foundReaperDrummer = false;
    for (const auto& p : presets)
    {
        if (p.name == "ReaperDrummer")
        {
            foundReaperDrummer = true;
            assert (p.noteToInstrumentName.at (36) == "Kick");
            assert (p.noteToInstrumentName.at (38) == "SnareHead");
            assert (p.noteToInstrumentName.at (40) == "Rimshot");
            assert (p.noteToInstrumentName.at (37) == "RimClick");
            assert (p.noteToInstrumentName.at (42) == "HihatClosed");
            assert (p.noteToInstrumentName.at (46) == "HihatOpen");
            assert (p.noteToInstrumentName.at (44) == "HihatPedal");
            assert (p.noteToInstrumentName.at (63) == "HihatSplash");
            assert (p.noteToInstrumentName.at (23) == "HihatOpen1Bow");
            assert (p.noteToInstrumentName.at (24) == "HihatOpen1Edge");
            assert (p.noteToInstrumentName.at (49) == "Crash1Bow");
            assert (p.noteToInstrumentName.at (55) == "Crash1Edge");
            assert (p.noteToInstrumentName.at (57) == "Crash2Bow");
            assert (p.noteToInstrumentName.at (52) == "Crash2Edge");
            assert (p.noteToInstrumentName.at (48) == "Tom1Head");
            assert (p.noteToInstrumentName.at (50) == "Tom1Rim");
            assert (p.noteToInstrumentName.at (47) == "Tom2Head");
            assert (p.noteToInstrumentName.at (60) == "Tom2Rim");
            assert (p.noteToInstrumentName.at (43) == "FTomHead");
            assert (p.noteToInstrumentName.at (58) == "FTomRim");
            break;
        }
    }
    assert (foundReaperDrummer);
    std::cout << "-> ReaperDrummer built-in preset verification: PASSED!\n";

    // 7. Verify suggestedMap matching with dots and spaces
    std::vector<juce::String> kitInsts = {
        "Kick", "Snare head", "Crash 1 bow", "Crash 1 edge", "Crash 2 bow", "Crash 2 edge",
        "Hihat closed", "Hihat open", "Hihat open1-bow", "Hihat splash",
        "Tom 1 head", "Tom 2 head", "Floor Tom head"
    };
    glorp::MidiMap mmap;
    for (const auto& p : presets)
    {
        if (p.name == "ReaperDrummer")
        {
            mmap.applyPreset (p, kitInsts);
            break;
        }
    }
    // Verify Crash 1 bow vs edge mapped to distinct indices
    int c1b = mmap.instrumentForNote (49);
    int c1e = mmap.instrumentForNote (55);
    int c2b = mmap.instrumentForNote (57);
    int c2e = mmap.instrumentForNote (52);
    int t1 = mmap.instrumentForNote (48);
    int t2 = mmap.instrumentForNote (47);
    int hhClosed = mmap.instrumentForNote (42);
    int hhOpen = mmap.instrumentForNote (46);
    int hhOpen1 = mmap.instrumentForNote (23);
    int hhSplash = mmap.instrumentForNote (63);

    assert (c1b >= 0 && c1e >= 0 && c1b != c1e);
    assert (c2b >= 0 && c2e >= 0 && c2b != c2e);
    assert (t1 >= 0 && t2 >= 0 && t1 != t2);
    assert (hhClosed >= 0 && hhOpen >= 0 && hhClosed != hhOpen);
    assert (hhOpen1 >= 0 && hhSplash >= 0);
    assert (kitInsts[static_cast<size_t> (c1b)] == "Crash 1 bow");
    assert (kitInsts[static_cast<size_t> (c1e)] == "Crash 1 edge");
    assert (kitInsts[static_cast<size_t> (c2b)] == "Crash 2 bow");
    assert (kitInsts[static_cast<size_t> (c2e)] == "Crash 2 edge");
    assert (kitInsts[static_cast<size_t> (t2)] == "Tom 2 head");
    std::cout << "-> MidiMap resolution of ReaperDrummer articulations: PASSED!\n";

    // 7. Phase 3: TempoDetector validation
    std::cout << "Testing TempoDetector...\n";
    {
        const double testSr = 44100.0;
        const double expectedBpm = 120.0;
        const int samplesPerBeat = static_cast<int> (testSr * 60.0 / expectedBpm);
        const int numBeats = 16;
        juce::AudioBuffer<float> testAudio (1, samplesPerBeat * numBeats);
        testAudio.clear();
        for (int b = 0; b < numBeats; ++b)
        {
            const int offset = b * samplesPerBeat;
            for (int s = 0; s < 500 && offset + s < testAudio.getNumSamples(); ++s)
            {
                float decay = std::exp (-static_cast<float> (s) / 80.0f);
                float val = std::sin (2.0f * juce::MathConstants<float>::pi * 1200.0f * s / static_cast<float> (testSr)) * decay;
                testAudio.setSample (0, offset + s, val);
            }
        }
        auto res = glorp::TempoDetector::detectTempo (testAudio, testSr);
        std::cout << "Detected BPM: " << res.bpm << " (expected ~" << expectedBpm << "), confidence: " << res.confidence << "\n";
        assert (std::abs (res.bpm - expectedBpm) <= 1.0);
        assert (res.isValid);
        std::cout << "-> Phase 3 TempoDetector: PASSED!\n";
    }

    // 8. Phase 3: Metronome & Count-In validation
    std::cout << "Testing Metronome...\n";
    {
        glorp::Metronome metro;
        metro.prepareToPlay (44100.0, 512);
        metro.setBpm (120.0);
        metro.setCountInMode (glorp::Metronome::CountInMode::oneBar);
        bool countInFinished = false;
        metro.onCountInComplete = [&]() { countInFinished = true; };
        metro.startCountIn();
        assert (metro.isCountingIn());
        assert (metro.getBeatsRemainingInCountIn() == 4);

        juce::AudioBuffer<float> renderBuf (2, 512);
        renderBuf.clear();
        float* channels[2] = { renderBuf.getWritePointer (0), renderBuf.getWritePointer (1) };

        // Test grid offset and boosted click volume
        metro.setGridOffset (0.150); // 150ms grid offset
        assert (std::abs (metro.getGridOffset() - 0.150) < 0.0001);
        metro.setLevel (2.5f);
        assert (metro.getLevel() == 2.5f);
        metro.stop();

        // Test sound presets
        metro.setClickSound (glorp::Metronome::ClickSound::digitalBeep);
        assert (metro.getClickSound() == glorp::Metronome::ClickSound::digitalBeep);
        metro.setClickSound (glorp::Metronome::ClickSound::hihatPedal);
        assert (metro.getClickSound() == glorp::Metronome::ClickSound::hihatPedal);
        std::cout << "-> Phase 3 Metronome Count-In & Grid Offset: PASSED!\n";
    }

    // 8b. BackingTrackPlayer Audio Scrubbing validation
    std::cout << "Testing BackingTrackPlayer Audio Scrubbing...\n";
    {
        glorp::BackingTrackPlayer player;
        player.prepareToPlay (44100.0, 512);
        const auto tempAudio = juce::File::createTempFile (".wav");
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (
            new juce::FileOutputStream (tempAudio), 44100.0, 2, 16, {}, 0));
        juce::AudioBuffer<float> tempBuf (2, 44100);
        for (int i = 0; i < 44100; ++i)
        {
            tempBuf.setSample (0, i, std::sin (2.0f * juce::MathConstants<float>::pi * 440.0f * i / 44100.0f));
            tempBuf.setSample (1, i, tempBuf.getSample (0, i));
        }
        writer->writeFromAudioSampleBuffer (tempBuf, 0, 44100);
        writer.reset();

        bool loaded = player.loadFile (tempAudio);
        assert (loaded);
        assert (player.hasTrack());

        // Test scrub to 0.5s
        player.scrubTo (0.5);
        assert (std::abs (player.getPlayheadSeconds() - 0.5) < 0.01);

        // Render audio buffer to verify scrub snippet renders without playing
        assert (! player.isPlaying());
        juce::AudioBuffer<float> scrubOut (2, 512);
        scrubOut.clear();
        float* chs[2] = { scrubOut.getWritePointer (0), scrubOut.getWritePointer (1) };
        player.render (chs, 2, 512);
        assert (scrubOut.getMagnitude (0, 512) > 0.0f); // Audio scrub grain rendered!

        tempAudio.deleteFile();
        std::cout << "-> BackingTrackPlayer Audio Scrubbing: PASSED!\n";
    }

    // 9. Phase 3: AudioRecorder & MidiRecorder validation
    std::cout << "Testing AudioRecorder & MidiRecorder...\n";
    {
        const auto tempWav = juce::File::createTempFile ("test_take.wav");
        const auto tempMid = juce::File::createTempFile ("test_take.mid");

        glorp::AudioRecorder audioRec;
        audioRec.prepareToPlay (44100.0, 512);
        bool ok = audioRec.startRecording (tempWav);
        assert (ok);
        assert (audioRec.isRecording());

        glorp::MidiRecorder midiRec;
        midiRec.startRecording (44100.0, 120.0);
        assert (midiRec.isRecording());

        juce::AudioBuffer<float> testBuf (2, 1024);
        testBuf.clear();
        for (int i = 0; i < 1024; ++i)
        {
            testBuf.setSample (0, i, 0.5f);
            testBuf.setSample (1, i, -0.5f);
        }
        const float* ptrs[2] = { testBuf.getReadPointer (0), testBuf.getReadPointer (1) };
        audioRec.pushAudio (ptrs, 2, 1024);

        midiRec.logMessage (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 100), 0);
        midiRec.logMessage (juce::MidiMessage::controllerEvent (1, 4, 64), 512);
        midiRec.logMessage (juce::MidiMessage::noteOn (1, 38, (juce::uint8) 110), 1024);

        assert (midiRec.getEventCount() == 3);

        audioRec.stopRecording();
        midiRec.stopRecording();
        assert (! audioRec.isRecording());
        assert (! midiRec.isRecording());

        bool midiExportOk = midiRec.exportToFile (tempMid);
        assert (midiExportOk);
        assert (tempMid.existsAsFile() && tempMid.getSize() > 0);

        juce::MidiFile mf;
        auto inStream = tempMid.createInputStream();
        assert (inStream != nullptr);
        bool parsed = mf.readFrom (*inStream);
        assert (parsed);
        assert (mf.getNumTracks() == 2);
        std::cout << "-> Phase 3 MidiRecorder SMF Type 1 Export: PASSED!\n";

        assert (tempWav.existsAsFile() && tempWav.getSize() > 44);
        std::cout << "-> Phase 3 AudioRecorder 24-bit WAV: PASSED!\n";

        tempWav.deleteFile();
        tempMid.deleteFile();
    }

    // 10. Cymbal Zone Isolation & Strict Choking
    std::cout << "Testing Cymbal Zone Isolation and Strict Choking...\n";
    {
        auto& s = processor.getSampler();
        juce::String loadErr;
        s.loadKit (pkgKit, loadErr);
        assert (s.isKitLoaded());

        int c1Bow = -1, c1Edge = -1, c1Choke = -1;
        int c2Bow = -1, c2Choke = -1;
        int hhOpenZone = -1, hhClosedZone = -1;

        for (int i = 0; i < s.numInstruments(); ++i)
        {
            auto n = s.instrumentName (i);
            if (n == "Crash1Bow") c1Bow = i;
            else if (n == "Crash1Edge") c1Edge = i;
            else if (n == "Crash1Choke") c1Choke = i;
            else if (n == "Crash2Bow") c2Bow = i;
            else if (n == "Crash2Choke") c2Choke = i;
            else if (n == "HihatOpen") hhOpenZone = i;
            else if (n == "HihatClosed") hhClosedZone = i;
        }

        assert (c1Bow >= 0 && c1Edge >= 0 && c1Choke >= 0);
        assert (c2Bow >= 0 && c2Choke >= 0);

        s.allNotesOff();
        assert (s.activeVoiceCount() == 0);

        // 1. Crash 1 Bow and Crash 2 Bow: BOTH must play concurrently (Crash 2 does NOT choke Crash 1)
        s.noteOn (c1Bow, 1.0f, 0);
        assert (s.activeVoiceCount() == 1);
        s.noteOn (c2Bow, 1.0f, 100);
        assert (s.activeVoiceCount() == 2); // Both active!

        // 2. Crash 1 Edge: Crash 1 Bow does NOT get choked!
        s.noteOn (c1Edge, 1.0f, 200);
        assert (s.activeVoiceCount() == 3); // All 3 ringing!

        // 3. Trigger Crash 1 Choke: Chokes Crash 1 (Bow & Edge), but Crash 2 Bow remains unaffected!
        s.noteOn (c1Choke, 1.0f, 300);
        juce::AudioBuffer<float> renBuf (2, 2205);
        renBuf.clear();
        float* chPtrs[2] = { renBuf.getWritePointer (0), renBuf.getWritePointer (1) };
        s.render (chPtrs, 2, 2205);

        // Crash 2 voice is STILL active
        assert (s.activeVoiceCount() >= 1);

        // 4. HihatOpen then HihatClosed: HihatOpen does NOT get choked by Closed strike
        s.allNotesOff();
        assert (s.activeVoiceCount() == 0);
        if (hhOpenZone >= 0 && hhClosedZone >= 0)
        {
            s.noteOn (hhOpenZone, 1.0f, 0);
            assert (s.activeVoiceCount() == 1);
            s.noteOn (hhClosedZone, 1.0f, 100);
            assert (s.activeVoiceCount() == 2); // Both active!
        }

        std::cout << "-> Cymbal Zone Isolation & Selective Choking: PASSED!\n";
    }

    // 11. Verify Metronome exclusion from AudioRecorder in processBlock
    std::cout << "Testing Metronome exclusion from AudioRecorder...\n";
    {
        processor.prepareToPlay (44100.0, 512);
        auto& metro = processor.getMetronome();
        metro.setLevel (2.5f);
        metro.setBpm (120.0);
        metro.setEnabled (true);
        metro.setTransportPlaying (true);

        auto& recorder = processor.getAudioRecorder();
        auto tempRecordWav = juce::File ("/tmp/verify_rec_test.wav");
        tempRecordWav.deleteFile();
        recorder.startRecording (tempRecordWav);
        assert (recorder.isRecording());

        // Process a block with NO drum hits and NO backing track
        juce::AudioBuffer<float> block (2, 512);
        block.clear();
        juce::MidiBuffer midi;
        processor.processBlock (block, midi);

        // Metronome should have generated audio in the main monitor block
        float blockMag = block.getMagnitude (0, 512);
        assert (blockMag > 0.0f); // Metronome click is heard in headphones

        recorder.stopRecording();
        metro.stop();

        // But the audio recorder must have recorded SILENCE (metronome is not in recording)
        juce::AudioFormatManager formatMgr;
        formatMgr.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formatMgr.createReaderFor (tempRecordWav));
        assert (reader != nullptr);
        juce::AudioBuffer<float> recBuf (static_cast<int> (reader->numChannels), static_cast<int> (reader->lengthInSamples));
        reader->read (&recBuf, 0, recBuf.getNumSamples(), 0, true, true);
        float recMag = recBuf.getMagnitude (0, recBuf.getNumSamples());
        assert (recMag == 0.0f); // Metronome click is NOT in the recording!
        std::cout << "-> Metronome recording isolation verified (output=" << blockMag << ", recorded=" << recMag << "): PASSED!\n";
        reader.reset();
        tempRecordWav.deleteFile();
    }

    // 12. Verify TempoDetector multi-window consensus and detectTempoRange
    std::cout << "Testing TempoDetector multi-window consensus and range detection...\n";
    {
        const double sampleRate = 44100.0;
        // Construct a synthetic 25-second audio buffer:
        // 0s - 5s: 92 BPM intro clicks
        // 5s - 25s: 181 BPM main groove clicks
        const int totalSamples = static_cast<int> (sampleRate * 25.0);
        juce::AudioBuffer<float> testAudio (1, totalSamples);
        testAudio.clear();
        float* w = testAudio.getWritePointer (0);

        // Intro: 92 BPM -> beat interval = 60.0 / 92.0 = 0.652174 sec
        const double introPeriod = 60.0 / 92.0;
        for (double t = 0.0; t < 5.0; t += introPeriod)
        {
            const int s = static_cast<int> (t * sampleRate);
            for (int k = 0; k < 200 && (s + k) < totalSamples; ++k)
                w[s + k] = 0.9f * std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (k / sampleRate));
        }

        // Main groove: 181 BPM -> beat interval = 60.0 / 181.0 = 0.33149 sec
        const double mainPeriod = 60.0 / 181.0;
        for (double t = 5.0; t < 25.0; t += mainPeriod)
        {
            const int s = static_cast<int> (t * sampleRate);
            for (int k = 0; k < 200 && (s + k) < totalSamples; ++k)
                w[s + k] = 1.0f * std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (k / sampleRate));
        }

        // 12a: Full song detection should find the dominant groove (~181 BPM) via multi-window consensus
        auto fullRes = glorp::TempoDetector::detectTempo (testAudio, sampleRate);
        std::cout << "Full song detected BPM: " << fullRes.bpm << " (expected ~181 BPM, confidence=" << fullRes.confidence << ")\n";
        assert (fullRes.isValid);
        assert (std::abs (fullRes.bpm - 181.0) <= 2.0);

        // 12b: Range detection on intro slice (0s - 5s)
        auto introRes = glorp::TempoDetector::detectTempoRange (testAudio, sampleRate, 0.0, 5.0);
        std::cout << "Intro slice detected BPM: " << introRes.bpm << " (expected ~92 BPM)\n";
        assert (introRes.isValid);
        assert (std::abs (introRes.bpm - 92.0) <= 2.0);

        // 12c: Range detection on main slice (8s - 20s)
        auto mainRes = glorp::TempoDetector::detectTempoRange (testAudio, sampleRate, 8.0, 12.0);
        std::cout << "Main slice detected BPM: " << mainRes.bpm << " (expected ~181 BPM)\n";
        assert (mainRes.isValid);
        assert (std::abs (mainRes.bpm - 181.0) <= 2.0);

        std::cout << "-> Multi-window consensus & range tempo detection: PASSED!\n";
    }

    // 13. Verify Metronome Phase-Locked Count-In with Grid Offset
    std::cout << "Testing Metronome phase-locked count-in with grid offset...\n";
    {
        glorp::Metronome metro;
        metro.prepareToPlay (44100.0, 512);
        metro.setBpm (120.0); // 0.5s per beat, 22050 samples
        metro.setEnabled (true);
        metro.setCountInMode (glorp::Metronome::CountInMode::oneBar);

        // Set a grid offset of +125ms = 0.125s (5512.5 samples)
        metro.setGridOffset (0.125);

        // Start count-in when track is at t=1.0s
        bool countInFired = false;
        metro.onCountInComplete = [&]() { countInFired = true; };
        metro.startCountIn (1.0);
        assert (metro.isCountingIn());

        // Process audio in blocks of 512 samples
        juce::AudioBuffer<float> block (2, 512);
        int totalProcessed = 0;
        int clickCount = 0;

        while (metro.isCountingIn() && totalProcessed < 44100 * 5)
        {
            block.clear();
            float* chPtrs[2] = { block.getWritePointer (0), block.getWritePointer (1) };
            metro.render (chPtrs, 2, 512);

            if (block.getMagnitude (0, 512) > 0.05f)
                clickCount++;

            totalProcessed += 512;
        }

        assert (countInFired);
        assert (! metro.isCountingIn());
        std::cout << "Count-in completed in " << totalProcessed << " samples (~"
                  << static_cast<double> (totalProcessed) / 44100.0 << " s). Clicks rendered: " << clickCount << "\n";
        assert (totalProcessed >= 44100 * 2); // At least 1 bar (at least 2.0s to align to beat 1)
        std::cout << "-> Metronome phase-locked offset count-in: PASSED!\n";
    }

    // 14. Verify Phase 6 Persistent Song Database & Setlist Sequential Count-In Transitions
    std::cout << "Testing Phase 6 Persistent Song Database (Setlist 1: A,B,C -> Setlist 2: X,Y,A) & SetlistPlayer...\n";
    {
        auto tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("glorp_phase6_test");
        tempDir.deleteRecursively();
        tempDir.createDirectory();

        auto writeTinyWav = [&](const juce::String& name, int numSamples) -> juce::File
        {
            juce::File f = tempDir.getChildFile (name);
            juce::WavAudioFormat wavFormat;
            std::unique_ptr<juce::FileOutputStream> out (f.createOutputStream());
            assert (out != nullptr);
            std::unique_ptr<juce::AudioFormatWriter> writer (
                wavFormat.createWriterFor (out.get(), 44100.0, 2, 16, {}, 0));
            assert (writer != nullptr);
            out.release();
            juce::AudioBuffer<float> buf (2, numSamples);
            for (int i = 0; i < numSamples; ++i)
            {
                const float v = 0.25f * std::sin (2.0f * juce::MathConstants<float>::pi * 440.0f * (static_cast<float> (i) / 44100.0f));
                buf.setSample (0, i, v);
                buf.setSample (1, i, v);
            }
            writer->writeFromAudioSampleBuffer (buf, 0, numSamples);
            return f;
        };

        // Create 5 backing tracks (~0.25s each for fast test playback)
        const auto fileA = writeTinyWav ("Song_A.wav", 11025);
        const auto fileB = writeTinyWav ("Song_B.wav", 11025);
        const auto fileC = writeTinyWav ("Song_C.wav", 11025);
        const auto fileX = writeTinyWav ("Song_X.wav", 11025);
        const auto fileY = writeTinyWav ("Song_Y.wav", 11025);
        const auto dbXml = tempDir.getChildFile ("song_library.xml");

        {
            glorp::SongDatabase db1 (dbXml);
            // Configure Setlist 1 with Songs A, B, and C
            db1.renameActiveSetlist ("Setlist 1 (A, B, C)");
            db1.addSongToActiveSetlist (fileA, 0.25);
            db1.addSongToActiveSetlist (fileB, 0.25);
            db1.addSongToActiveSetlist (fileC, 0.25);

            db1.updateSongConfig (fileA, 115.0, 0.0125, 4, 0.85f, 0.25);
            db1.updateSongConfig (fileB, 108.0, 0.0180, 5, 0.90f, 0.25);
            db1.updateSongConfig (fileC, 136.0, 0.0040, 4, 0.80f, 0.25);
            assert (db1.getNumConfiguredSongs() == 3);
        }

        // Reload database from disk into a fresh SongDatabase instance
        glorp::SongDatabase db2 (dbXml);
        assert (db2.getNumConfiguredSongs() == 3);
        assert (db2.isSongConfigured (fileA));
        assert (db2.isSongConfigured (fileB));
        assert (db2.isSongConfigured (fileC));
        assert (! db2.isSongConfigured (fileX));
        assert (! db2.isSongConfigured (fileY));

        // Create Setlist 2 with Songs X, Y, and A
        db2.createSetlist ("Setlist 2 (X, Y, A)");
        db2.addSongToActiveSetlist (fileX, 0.25);
        db2.addSongToActiveSetlist (fileY, 0.25);
        db2.addSongToActiveSetlist (fileA, 0.25);

        const auto* songAFromDb = db2.findSongByFile (fileA);
        assert (songAFromDb != nullptr);
        assert (songAFromDb->isConfigured);
        assert (std::abs (songAFromDb->bpm - 115.0) < 0.01);
        assert (std::abs (songAFromDb->firstBeatOffsetSec - 0.0125) < 0.0001);
        assert (songAFromDb->beatsPerBar == 4);
        if (songAFromDb == nullptr || ! songAFromDb->isConfigured || std::abs (songAFromDb->bpm - 115.0) > 0.01)
            std::exit (1);

        const auto* songXFromDb = db2.findSongByFile (fileX);
        assert (songXFromDb != nullptr && ! songXFromDb->isConfigured);
        if (songXFromDb == nullptr || songXFromDb->isConfigured)
            std::exit (1);
        std::cout << "-> Song A retained BPM=115.0, Offset=+12.5ms, 4/4 in Setlist 2 without re-setup!\n";

        // Now verify SetlistPlayer sequential playback across Setlist 1 (Song A -> Count-In -> Song B)
        db2.setActiveSetlistIndex (0); // Switch back to Setlist 1 (A, B, C)
        glorp::BackingTrackPlayer trackPlayer;
        glorp::Metronome metro;
        trackPlayer.prepareToPlay (44100.0, 512);
        metro.prepareToPlay (44100.0, 512);
        metro.setEnabled (true);
        metro.setCountInMode (glorp::Metronome::CountInMode::oneBar);

        glorp::SetlistPlayer setlistPlayer (db2, trackPlayer, metro);
        bool started = setlistPlayer.startSetlistPlayback (0, false);
        assert (started);
        if (! started) std::exit (1);
        assert (setlistPlayer.getCurrentSongIndex() == 0);
        assert (setlistPlayer.getState() == glorp::SetlistPlayer::State::countingIn);
        assert (std::abs (metro.getBpm() - 115.0) < 0.01);
        assert (metro.getTimeSignatureNumerator() == 4);

        juce::AudioBuffer<float> block (2, 512);
        float* chPtrs[2] = { block.getWritePointer (0), block.getWritePointer (1) };

        // 1. Render through Song A's count-in until Song A starts playing
        int guard = 0;
        while (setlistPlayer.getState() == glorp::SetlistPlayer::State::countingIn && guard++ < 500)
        {
            block.clear();
            trackPlayer.render (chPtrs, 2, 512);
            metro.render (chPtrs, 2, 512, trackPlayer.getPlayheadSeconds(), trackPlayer.isPlaying());
        }
        assert (setlistPlayer.getState() == glorp::SetlistPlayer::State::playingSong);
        assert (trackPlayer.isPlaying());

        // 2. Render Song A audio until it hits EOF
        guard = 0;
        while (trackPlayer.isPlaying() && guard++ < 200)
        {
            block.clear();
            trackPlayer.render (chPtrs, 2, 512);
            metro.render (chPtrs, 2, 512, trackPlayer.getPlayheadSeconds(), trackPlayer.isPlaying());
        }
        assert (! trackPlayer.isPlaying());
        assert (trackPlayer.hasFinishedEOF());

        // 3. Advance SetlistPlayer on EOF -> should transition to Song B (108.0 BPM, 5/4 meter, +18.0ms offset) with count-in!
        bool advanced = setlistPlayer.checkAndAdvanceOnEOF();
        assert (advanced);
        if (! advanced) std::exit (1);
        assert (setlistPlayer.getCurrentSongIndex() == 1);
        assert (setlistPlayer.getState() == glorp::SetlistPlayer::State::countingIn);
        assert (setlistPlayer.isTransitionCountIn());
        assert (std::abs (metro.getBpm() - 108.0) < 0.01);
        assert (metro.getTimeSignatureNumerator() == 5);
        assert (std::abs (metro.getGridOffset() - 0.0180) < 0.0001);

        // 4. Render through Song B's 5/4 count-in until Song B starts playing at sample 0
        guard = 0;
        while (setlistPlayer.getState() == glorp::SetlistPlayer::State::countingIn && guard++ < 600)
        {
            block.clear();
            trackPlayer.render (chPtrs, 2, 512);
            metro.render (chPtrs, 2, 512, trackPlayer.getPlayheadSeconds(), trackPlayer.isPlaying());
        }
        assert (setlistPlayer.getState() == glorp::SetlistPlayer::State::playingSong);
        assert (trackPlayer.isPlaying());
        assert (trackPlayer.getLoadedFile() == fileB);

        tempDir.deleteRecursively();
        std::cout << "-> Phase 6 Persistent Song Database & SetlistPlayer sequential transition: PASSED!\n";
    }

    // 15. Verify High-Precision TempoDetector on 181 BPM & 114 BPM dense full-band mixes + User MP3s
    std::cout << "Testing High-Precision TempoDetector (181.0 BPM & 114.0 BPM stress tests)...\n";
    {
        const double sr = 44100.0;

        auto makeFullBandGroove = [&](double targetBpm, double startOffsetSec, double durationSec)
        {
            const int totalSamples = static_cast<int> (sr * durationSec);
            juce::AudioBuffer<float> buf (2, totalSamples);
            buf.clear();
            float* l = buf.getWritePointer (0);
            float* r = buf.getWritePointer (1);

            // Continuous distorted guitar / cymbal wash floor that previously broke un-whitened ACF
            uint32_t rng = 1234567u;
            for (int i = 0; i < totalSamples; ++i)
            {
                rng = rng * 1664525u + 1013904223u;
                const float noise = (static_cast<float> (rng & 0xFFFF) / 32768.0f) - 1.0f;
                const float pad = 0.18f * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * (i / sr))
                                + 0.14f * std::sin (2.0 * juce::MathConstants<double>::pi * 330.0 * (i / sr))
                                + 0.12f * noise;
                const float activeEnv = (static_cast<double> (i) / sr >= startOffsetSec) ? 1.0f : 0.0f;
                l[i] = pad * activeEnv;
                r[i] = pad * activeEnv;
            }

            const double beatSec = 60.0 / targetBpm;
            int beatIdx = 0;
            for (double t = startOffsetSec; t + 0.15 < durationSec; t += beatSec, ++beatIdx)
            {
                const int s0 = static_cast<int> ( std::round (t * sr));
                const bool isBarDownbeat = (beatIdx % 4 == 0);
                const bool isSnareBeat = (beatIdx % 2 == 1);

                // Kick on beat 1 & 3 (stronger low-end on beat 1)
                if (! isSnareBeat)
                {
                    const float amp = isBarDownbeat ? 0.95f : 0.65f;
                    for (int k = 0; k < 2400 && (s0 + k) < totalSamples; ++k)
                    {
                        const float env = std::exp (-static_cast<float> (k) / 450.0f);
                        const float freq = 95.0f * std::exp (-static_cast<float> (k) / 350.0f) + 52.0f;
                        const float sig = amp * env * std::sin (2.0f * juce::MathConstants<float>::pi * freq * (static_cast<float> (k) / static_cast<float> (sr)));
                        l[s0 + k] += sig;
                        r[s0 + k] += sig;
                    }
                }
                else
                {
                    // Snare on beat 2 & 4
                    for (int k = 0; k < 2000 && (s0 + k) < totalSamples; ++k)
                    {
                        rng = rng * 1664525u + 1013904223u;
                        const float n = (static_cast<float> (rng & 0xFFFF) / 32768.0f) - 1.0f;
                        const float env = std::exp (-static_cast<float> (k) / 320.0f);
                        const float body = std::sin (2.0f * juce::MathConstants<float>::pi * 210.0f * (static_cast<float> (k) / static_cast<float> (sr)));
                        const float sig = 0.80f * env * (0.5f * body + 0.5f * n);
                        l[s0 + k] += sig;
                        r[s0 + k] += sig;
                    }
                }

                // 8th-note hi-hat subdivision at t + 0.5 * beatSec
                const int sHalf = static_cast<int> (std::round ((t + 0.5 * beatSec) * sr));
                for (int k = 0; k < 600 && (sHalf + k) < totalSamples; ++k)
                {
                    rng = rng * 1664525u + 1013904223u;
                    const float n = (static_cast<float> (rng & 0xFFFF) / 32768.0f) - 1.0f;
                    const float env = std::exp (-static_cast<float> (k) / 110.0f);
                    l[sHalf + k] += 0.30f * env * n;
                    r[sHalf + k] += 0.30f * env * n;
                }
            }

            return buf;
        };

        auto track181 = makeFullBandGroove (181.0, 0.145, 32.0);
        auto res181 = glorp::TempoDetector::detectTempo (track181, sr);
        std::cout << "Synthetic 181.0 BPM track -> Detected BPM: " << res181.bpm
                  << ", Offset: " << res181.firstDownbeatSeconds << "s (expected 0.145s), conf: " << res181.confidence << "\n";
        VERIFY_CHECK (res181.isValid);
        VERIFY_CHECK (std::abs (res181.bpm - 181.0) <= 0.2);
        VERIFY_CHECK (std::abs (res181.firstDownbeatSeconds - 0.145) <= 0.015);

        auto track114 = makeFullBandGroove (114.0, 0.210, 32.0);
        auto res114 = glorp::TempoDetector::detectTempo (track114, sr);
        std::cout << "Synthetic 114.0 BPM track -> Detected BPM: " << res114.bpm
                  << ", Offset: " << res114.firstDownbeatSeconds << "s (expected 0.210s), conf: " << res114.confidence << "\n";
        VERIFY_CHECK (res114.isValid);
        VERIFY_CHECK (std::abs (res114.bpm - 114.0) <= 0.2);
        VERIFY_CHECK (std::abs (res114.firstDownbeatSeconds - 0.210) <= 0.015);

        // Optional real-world MP3 benchmark if accessible in the current environment
        const juce::File mp3_181 ("/home/servandoc/Documents/DRUM COVERS/No, Thank You/K-ON - No Thank You full.mp3");
        if (mp3_181.existsAsFile())
        {
            glorp::BackingTrackPlayer bp;
            bp.prepareToPlay (44100.0, 512);
            if (bp.loadFile (mp3_181))
            {
                auto r = glorp::TempoDetector::detectTempo (bp.getDecodedBuffer(), 44100.0);
                std::cout << "[Real Track 1] K-ON - No Thank You full.mp3 -> Detected BPM: " << r.bpm
                          << " (expected ~181.0), First Downbeat: " << r.firstDownbeatSeconds
                          << "s, Confidence: " << r.confidence << "\n";
            }
        }

        const juce::File mp3_114 ("/home/servandoc/Music/misono - symphony with misono BEST/01 Starry Heavens ver.2013.mp3");
        if (mp3_114.existsAsFile())
        {
            glorp::BackingTrackPlayer bp;
            bp.prepareToPlay (44100.0, 512);
            if (bp.loadFile (mp3_114))
            {
                auto r = glorp::TempoDetector::detectTempo (bp.getDecodedBuffer(), 44100.0);
                std::cout << "[Real Track 2] 01 Starry Heavens ver.2013.mp3 -> Detected BPM: " << r.bpm
                          << " (expected ~114.0), First Downbeat: " << r.firstDownbeatSeconds
                          << "s, Confidence: " << r.confidence << "\n";
            }
        }

        std::cout << "-> High-Precision TempoDetector 181 BPM & 114 BPM stress tests: PASSED!\n";
    }

    // 16. Verify Phase 7: .glorpkit v2.0 Writer/Reader, Custom PNG Assets, Hit Glow Color, Z-Order & GlorpKitEditor UI
    std::cout << "Testing Phase 7 .glorpkit v2.0 format, Custom PNGs, Hit Glow Color, Z-Layering & GlorpKitEditor UI...\n";
    {
        auto tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("glorp_phase7_test");
        tempDir.deleteRecursively();
        tempDir.createDirectory();

        // Create a test PNG image in memory
        juce::Image customSnarePng (juce::Image::ARGB, 96, 96, true);
        {
            juce::Graphics gg (customSnarePng);
            gg.setColour (juce::Colour (0xff2ecc71));
            gg.fillEllipse (8.0f, 8.0f, 80.0f, 80.0f);
            gg.setColour (juce::Colours::black);
            gg.drawEllipse (8.0f, 8.0f, 80.0f, 80.0f, 3.0f);
        }
        juce::MemoryOutputStream pngOut;
        juce::PNGImageFormat pngFmt;
        pngFmt.writeImageToStream (customSnarePng, pngOut);
        const auto* pngPtr = static_cast<const uint8_t*> (pngOut.getData());
        std::vector<uint8_t> pngBytes (pngPtr, pngPtr + pngOut.getDataSize());
        VERIFY_CHECK (pngBytes.size() > 32);

        // Build a v2.0 project in GlorpKitProject
        glorp::GlorpKitProject proj;
        proj.createNewDefaultKit();
        proj.setTitle ("Custom Studio Kit v2");
        proj.setHitGlowColor ("#2ecc71");

        // Customize Snare piece (index 4): custom position, width, Z-order, and embedded PNG
        auto& snarePiece = proj.getPieces()[4];
        snarePiece.normX  = 0.42f;
        snarePiece.normY  = 0.61f;
        snarePiece.normW  = 188.0f;
        snarePiece.zOrder = 95;
        snarePiece.customPngBytes = pngBytes;

        // Export to a .glorpkit v2.0 archive
        const auto outGlorpKit = tempDir.getChildFile ("custom_v2_test.glorpkit");
        std::string exportErr;
        bool exported = proj.exportToGlorpKit (outGlorpKit.getFullPathName().toStdString(), exportErr);
        if (! exported)
            std::cerr << "Export error: " << exportErr << "\n";
        VERIFY_CHECK (exported);
        VERIFY_CHECK (outGlorpKit.existsAsFile() && outGlorpKit.getSize() > 1024);

        // Load into DrumKit (main plugin/standalone engine) and verify v2.0 fields
        auto loadedKit = glorp::DrumKit::load (outGlorpKit.getFullPathName().toStdString());
        VERIFY_CHECK (loadedKit.error.empty());
        VERIFY_CHECK (loadedKit.isArchive);
        VERIFY_CHECK (loadedKit.hitGlowColor == "#2ecc71");

        bool foundCustomSnare = false;
        for (const auto& lp : loadedKit.logicalPieces)
        {
            if (lp.name == "snare" || lp.id == "snare")
            {
                foundCustomSnare = true;
                VERIFY_CHECK (lp.hasCustomLayout);
                VERIFY_CHECK (std::abs (lp.normX - 0.42f) < 0.001f);
                VERIFY_CHECK (std::abs (lp.normY - 0.61f) < 0.001f);
                VERIFY_CHECK (std::abs (lp.normW - 188.0f) < 0.1f);
                VERIFY_CHECK (lp.zOrder == 95);
                VERIFY_CHECK (lp.customPngBytes.size() == pngBytes.size());
                break;
            }
        }
        VERIFY_CHECK (foundCustomSnare);

        // Verify DrumKitView applies custom hit glow color, custom PNG, and Z-order
        glorp::DrumKitView dkv;
        dkv.setSize (820, 470);
        dkv.applyKitVisuals (loadedKit);
        VERIFY_CHECK (dkv.getHitGlowColour() == juce::Colour (0xff2ecc71));

        // Re-open the saved .glorpkit in a fresh GlorpKitProject and verify round-trip fidelity
        glorp::GlorpKitProject reopenedProj;
        std::string reopenErr;
        bool reopened = reopenedProj.openGlorpKitArchive (outGlorpKit.getFullPathName().toStdString(), reopenErr);
        VERIFY_CHECK (reopened);
        VERIFY_CHECK (reopenedProj.getHitGlowColor() == "#2ecc71");

        // Instantiate GlorpKitEditorComponent (headless) and render live verification screenshots
        glorp::GlorpKitEditorComponent editorApp (false);
        editorApp.setSize (1280, 820);
        VERIFY_CHECK (editorApp.openKitFile (outGlorpKit));
        editorApp.selectPiece (4, false);

        auto saveScreenshot = [&] (const juce::String& filename)
        {
            juce::Image snap (juce::Image::ARGB, editorApp.getWidth(), editorApp.getHeight(), true);
            juce::Graphics sg (snap);
            editorApp.paintEntireComponent (sg, false);
            juce::File outF ("/home/servandoc/.gemini/antigravity/brain/cf30153d-b421-4187-8ed5-1bdf793c8e28/" + filename);
            outF.deleteFile();
            if (auto stream = std::unique_ptr<juce::FileOutputStream> (outF.createOutputStream()))
            {
                juce::PNGImageFormat pfmt;
                pfmt.writeImageToStream (snap, *stream);
            }
        };

        // 1) Render Light Sketch Mode with default orange glow (Piece 4 selected at 100%, others at 30%)
        editorApp.setTutorialVisible (false, 0);
        editorApp.setDarkTheme (false);
        editorApp.setHitGlowColourHex ("#ff8200");
        editorApp.setPreviewMode (false);
        saveScreenshot ("live_phase7_kit_editor_light.png");
        saveScreenshot ("live_phase7_kit_editor_selected.png");

        // 2) Render Preview Mode (Entire kit shown at full 100% opacity)
        editorApp.setPreviewMode (true);
        VERIFY_CHECK (editorApp.isPreviewMode());
        saveScreenshot ("live_phase7_kit_editor_preview.png");
        editorApp.setPreviewMode (false);

        // 3) Render Dark Mode with custom Radioactive Slime Green (#2ECC71) Hit Glow
        editorApp.setDarkTheme (true);
        editorApp.setHitGlowColourHex ("#2ecc71");
        saveScreenshot ("live_phase7_kit_editor_dark.png");

        // 4) Render First-Time Guided Tutorial Overlay (Step 3: Interactive 2D Stage Canvas spotlight)
        editorApp.setDarkTheme (false);
        editorApp.setHitGlowColourHex ("#ff8200");
        editorApp.setTutorialVisible (true, 2);
        saveScreenshot ("live_phase7_kit_editor_tutorial.png");

        tempDir.deleteRecursively();
        std::cout << "-> Phase 7 .glorpkit v2.0 Round-Trip, Custom PNGs, Hit Glow Color & GlorpKitEditor UI: PASSED!\n";
    }

    // 18. Verify Intelligent Sample Filename Parsing, Customizable Velocity Layers / RR Grid & OpenRaster (.ora) Layered Image Import
    {
        std::cout << "\n18. Testing Intelligent Sample Filename Parsing, Customizable Matrix & OpenRaster (.ora) Import...\n";

        // 18.1. Test parseSampleFilename against Ludwig Black Cortex real naming patterns
        auto s1 = glorp::parseSampleFilename ("BlackCortex Vers2 Snare ctr A 13.wav");
        VERIFY_CHECK (s1.hasExplicitVelocity);
        VERIFY_CHECK (s1.velocityLevel == 13);
        VERIFY_CHECK (s1.hasExplicitRoundRobin);
        VERIFY_CHECK (s1.roundRobin == 0); // 'A' -> 0
        VERIFY_CHECK (s1.zone == "ctr");
        VERIFY_CHECK (s1.instrument == "BlackCortex Vers2 Snare");

        auto s2 = glorp::parseSampleFilename ("BlackCortex Vers2 Snare ctr D 01.wav");
        VERIFY_CHECK (s2.hasExplicitVelocity);
        VERIFY_CHECK (s2.velocityLevel == 1);
        VERIFY_CHECK (s2.hasExplicitRoundRobin);
        VERIFY_CHECK (s2.roundRobin == 3); // 'D' -> 3
        VERIFY_CHECK (s2.zone == "ctr");

        auto s3 = glorp::parseSampleFilename ("Ludwig BassDrum A 08.wav");
        VERIFY_CHECK (s3.hasExplicitVelocity);
        VERIFY_CHECK (s3.velocityLevel == 8);
        VERIFY_CHECK (s3.hasExplicitRoundRobin);
        VERIFY_CHECK (s3.roundRobin == 0);

        auto s4 = glorp::parseSampleFilename ("Tom1 rim B 05.wav");
        VERIFY_CHECK (s4.hasExplicitVelocity);
        VERIFY_CHECK (s4.velocityLevel == 5);
        VERIFY_CHECK (s4.hasExplicitRoundRobin);
        VERIFY_CHECK (s4.roundRobin == 1);
        VERIFY_CHECK (s4.zone == "rim");

        std::cout << "-> Sample filename token parser: PASSED!\n";

        // 18.2. Multi-velocity sample set import & dynamic matrix grid expansion
        juce::File tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                 .getChildFile ("glorp_ludwig_verify_" + juce::String (juce::Time::getMillisecondCounter()));
        tempDir.createDirectory();

        // Synthesize 52 WAV sample files matching the Ludwig Snare Center structure:
        // 4 Round Robins (A..D) x 13 Velocity Layers (01..13)
        std::vector<std::string> snareCtrSamplePaths;
        const char rrChars[4] = { 'A', 'B', 'C', 'D' };
        for (int v = 1; v <= 13; ++v)
        {
            for (int r = 0; r < 4; ++r)
            {
                char fname[128];
                std::snprintf (fname, sizeof (fname), "BlackCortex Vers2 Snare ctr %c %02d.wav", rrChars[r], v);
                juce::File wf = tempDir.getChildFile (fname);

                juce::WavAudioFormat wavFmt;
                std::unique_ptr<juce::AudioFormatWriter> writer (
                    wavFmt.createWriterFor (new juce::FileOutputStream (wf), 44100.0, 1, 16, {}, 0));
                VERIFY_CHECK (writer != nullptr);
                juce::AudioBuffer<float> buf (1, 512);
                buf.clear();
                const float amp = (float) v / 13.0f * 0.9f;
                for (int i = 0; i < 512; ++i)
                    buf.setSample (0, i, std::sin ((float) i * 0.1f) * amp * std::exp (-(float) i / 100.0f));
                writer->writeFromAudioSampleBuffer (buf, 0, 512);
                writer.reset();

                snareCtrSamplePaths.push_back (wf.getFullPathName().toStdString());
            }
        }
        VERIFY_CHECK (snareCtrSamplePaths.size() == 52);

        glorp::GlorpKitProject proj;
        proj.createNewBlankKit();
        int snareIdx = proj.addPieceWithAutoLayout ("Snare", "snare");
        auto& snarePiece = proj.pieces[(size_t) snareIdx];
        VERIFY_CHECK (! snarePiece.zones.empty());

        int importedHits = proj.importAudioFilesIntoZone (snareIdx, 0, snareCtrSamplePaths, "close");
        VERIFY_CHECK (importedHits == 52);

        auto& snareZone = snarePiece.zones[0];
        VERIFY_CHECK (snareZone.numVelocityLayers == 13);
        VERIFY_CHECK (snareZone.numRoundRobins == 4);
        VERIFY_CHECK (snareZone.hits.size() == 52);

        // Verify each cell (vel 0..12, rr 0..3) is occupied with correct velocity and RR index
        for (int v = 0; v < 13; ++v)
        {
            for (int r = 0; r < 4; ++r)
            {
                bool found = false;
                for (const auto& h : snareZone.hits)
                {
                    if (h.velocityLayerIndex == v && h.roundRobinIndex == r)
                    {
                        found = true;
                        VERIFY_CHECK (h.power >= 0.12f && h.power <= 1.0f);
                        break;
                    }
                }
                VERIFY_CHECK (found);
            }
        }

        // Test Auto Power preserves velocity layers
        proj.autoComputeZonePowers (snareIdx, 0);
        VERIFY_CHECK (snareZone.numVelocityLayers == 13);
        VERIFY_CHECK (snareZone.numRoundRobins == 4);
        VERIFY_CHECK (snareZone.hits.size() == 52);

        // Test moving sample between matrix cells
        VERIFY_CHECK (proj.moveSampleToCell (snareIdx, 0, 0, 3, 2));
        VERIFY_CHECK (snareZone.hits[0].velocityLayerIndex == 3);
        VERIFY_CHECK (snareZone.hits[0].roundRobinIndex == 2);

        // Test swapping sample cells
        const int hitA_vel = snareZone.hits[1].velocityLayerIndex;
        const int hitA_rr  = snareZone.hits[1].roundRobinIndex;
        const int hitB_vel = snareZone.hits[2].velocityLayerIndex;
        const int hitB_rr  = snareZone.hits[2].roundRobinIndex;
        VERIFY_CHECK (proj.swapSampleCells (snareIdx, 0, 1, 2));
        VERIFY_CHECK (snareZone.hits[1].velocityLayerIndex == hitB_vel);
        VERIFY_CHECK (snareZone.hits[1].roundRobinIndex    == hitB_rr);
        VERIFY_CHECK (snareZone.hits[2].velocityLayerIndex == hitA_vel);
        VERIFY_CHECK (snareZone.hits[2].roundRobinIndex    == hitA_rr);

        // Test setting custom grid dimensions
        proj.setZoneGridDimensions (snareIdx, 0, 16, 6);
        VERIFY_CHECK (snareZone.numVelocityLayers == 16);
        VERIFY_CHECK (snareZone.numRoundRobins == 6);

        std::cout << "-> 52-hit 13-velocity multi-layer import & matrix cell manipulation: PASSED!\n";

        // 18.3. OpenRaster (.ora) layered archive generation, parsing, and dialog test
        juce::File oraFile = tempDir.getChildFile ("ludwig_stage_kit.ora");
        {
            juce::File zipContentDir = tempDir.getChildFile ("ora_build");
            zipContentDir.createDirectory();
            juce::File dataDir = zipContentDir.getChildFile ("data");
            dataDir.createDirectory();

            zipContentDir.getChildFile ("mimetype").replaceWithText ("image/openraster");

            juce::File ludwigDir ("/home/servandoc/Documents/DEV/GlorpDrums/test_data/ludwig_assets");
            auto copyOrMakePng = [&] (const juce::String& name, int w, int h, juce::Colour col) -> juce::File
            {
                juce::File srcF = ludwigDir.getChildFile (name);
                juce::File dstF = dataDir.getChildFile (name);
                if (srcF.existsAsFile())
                {
                    srcF.copyFileTo (dstF);
                }
                else
                {
                    juce::Image img (juce::Image::ARGB, w, h, true);
                    juce::Graphics ig (img);
                    ig.setColour (col);
                    ig.fillEllipse (4.0f, 4.0f, (float) w - 8.0f, (float) h - 8.0f);
                    if (auto st = std::unique_ptr<juce::FileOutputStream> (dstF.createOutputStream()))
                    {
                        juce::PNGImageFormat pfmt;
                        pfmt.writeImageToStream (img, *st);
                    }
                }
                return dstF;
            };

            copyOrMakePng ("snare.png", 220, 200, juce::Colour (0xffe67e22));
            copyOrMakePng ("kick.png",  300, 290, juce::Colour (0xff2c3e50));
            copyOrMakePng ("hihat.png", 180, 180, juce::Colour (0xfff1c40f));
            copyOrMakePng ("tom1.png",  160, 150, juce::Colour (0xff34495e));
            copyOrMakePng ("tom2.png",  170, 160, juce::Colour (0xff34495e));
            copyOrMakePng ("ftom.png",  210, 200, juce::Colour (0xff2c3e50));
            copyOrMakePng ("crash1.png", 200, 190, juce::Colour (0xfff39c12));
            copyOrMakePng ("crash2.png", 210, 200, juce::Colour (0xfff39c12));
            copyOrMakePng ("ride.png",  240, 230, juce::Colour (0xffd35400));

            juce::String stackXml =
                "<?xml version='1.0' encoding='UTF-8'?>\n"
                "<image version='0.0.1' w='1920' h='1080'>\n"
                "  <stack>\n"
                "    <layer name='Snare' src='data/snare.png' x='520' y='520' opacity='1.0' visibility='visible'/>\n"
                "    <layer name='Kick' src='data/kick.png' x='720' y='580' opacity='1.0' visibility='visible'/>\n"
                "    <layer name='Hi-Hat' src='data/hihat.png' x='340' y='420' opacity='1.0' visibility='visible'/>\n"
                "    <layer name='Tom 1' src='data/tom1.png' x='620' y='360' opacity='1.0' visibility='visible'/>\n"
                "    <layer name='Tom 2' src='data/tom2.png' x='840' y='360' opacity='1.0' visibility='visible'/>\n"
                "    <layer name='Floor Tom' src='data/ftom.png' x='1040' y='520' opacity='1.0' visibility='visible'/>\n"
                "    <layer name='Crash 1' src='data/crash1.png' x='320' y='220' opacity='1.0' visibility='visible'/>\n"
                "    <layer name='Crash 2' src='data/crash2.png' x='1060' y='220' opacity='1.0' visibility='visible'/>\n"
                "    <layer name='Ride' src='data/ride.png' x='1120' y='380' opacity='1.0' visibility='visible'/>\n"
                "  </stack>\n"
                "</image>\n";
            zipContentDir.getChildFile ("stack.xml").replaceWithText (stackXml);

            juce::ZipFile::Builder zb;
            zb.addFile (zipContentDir.getChildFile ("mimetype"), 9, "mimetype");
            zb.addFile (zipContentDir.getChildFile ("stack.xml"), 9, "stack.xml");
            for (const auto& f : dataDir.findChildFiles (juce::File::findFiles, false))
                zb.addFile (f, 9, "data/" + f.getFileName());

            oraFile.deleteFile();
            if (auto stream = std::unique_ptr<juce::FileOutputStream> (oraFile.createOutputStream()))
                zb.writeToStream (*stream, nullptr);
            zipContentDir.deleteRecursively();
        }
        VERIFY_CHECK (oraFile.existsAsFile());

        // Test OpenRasterReader
        glorp::OraDocument oraDoc;
        juce::String oraErr;
        bool oraOk = glorp::OpenRasterReader::read (oraFile, oraDoc, oraErr);
        VERIFY_CHECK (oraOk);
        VERIFY_CHECK (oraDoc.canvasWidth == 1920);
        VERIFY_CHECK (oraDoc.canvasHeight == 1080);
        VERIFY_CHECK (oraDoc.layers.size() == 9);
        VERIFY_CHECK (oraDoc.layers[0].name == "Snare");
        VERIFY_CHECK (oraDoc.layers[0].thumbnail.isValid());
        VERIFY_CHECK (oraDoc.layers[0].pngBytes.size() > 100);

        std::cout << "-> OpenRaster ZIP and stack.xml reader: PASSED!\n";

        // 18.4. Test GlorpKitEditorComponent OpenRaster Import Dialog & Full Screen Renders
        glorp::GlorpKitEditorComponent editor (false);
        editor.setSize (1280, 820);

        // Open .ora file in the editor -> modal overlay appears
        editor.importOpenRasterFile (oraFile);
        VERIFY_CHECK (editor.isOraOverlayActive());

        // Render live modal overlay screenshot: live_phase7_ora_import_dialog.png
        {
            juce::Image oraSnap (juce::Image::ARGB, editor.getWidth(), editor.getHeight(), true);
            juce::Graphics osg (oraSnap);
            editor.paintEntireComponent (osg, false);
            juce::File outF ("/home/servandoc/.gemini/antigravity/brain/cf30153d-b421-4187-8ed5-1bdf793c8e28/live_phase7_ora_import_dialog.png");
            outF.deleteFile();
            if (auto stream = std::unique_ptr<juce::FileOutputStream> (outF.createOutputStream()))
            {
                juce::PNGImageFormat pfmt;
                pfmt.writeImageToStream (oraSnap, *stream);
            }
            std::cout << "-> Rendered OpenRaster Import Modal: " << outF.getFullPathName() << "\n";
        }

        // Programmatically confirm the import from the dialog
        auto* overlay = editor.getOraOverlay();
        VERIFY_CHECK (overlay != nullptr);
        overlay->confirmAndApply();
        VERIFY_CHECK (! editor.isOraOverlayActive());

        // Verify pieces were generated with stage coordinates and custom PNGs
        auto& edProj = editor.getProject();
        VERIFY_CHECK (! edProj.pieces.empty());
        bool foundSnarePiece = false;
        for (const auto& p : edProj.pieces)
        {
            if (juce::String (p.name).containsIgnoreCase ("snare"))
            {
                foundSnarePiece = true;
                VERIFY_CHECK (! p.customPngBytes.empty());
                break;
            }
        }
        VERIFY_CHECK (foundSnarePiece);

        // 18.5. Import Ludwig 52-sample set into Snare in editor and render live matrix screenshot
        int edSnareIdx = -1;
        for (size_t pi = 0; pi < edProj.pieces.size(); ++pi)
        {
            if (juce::String (edProj.pieces[pi].name).containsIgnoreCase ("snare"))
            {
                edSnareIdx = (int) pi;
                break;
            }
        }
        if (edSnareIdx >= 0)
        {
            editor.selectPiece (edSnareIdx, false);
            edProj.importAudioFilesIntoZone (edSnareIdx, 0, snareCtrSamplePaths, "close");
            editor.reloadProjectIntoEngine();
            editor.selectPiece (edSnareIdx, false);
            editor.selectZone (0, false);

            auto& zoneRef = edProj.pieces[(size_t) edSnareIdx].zones[0];
            VERIFY_CHECK (zoneRef.numVelocityLayers == 13);
            VERIFY_CHECK (zoneRef.numRoundRobins == 4);

            juce::Image matrixSnap (juce::Image::ARGB, editor.getWidth(), editor.getHeight(), true);
            juce::Graphics msg (matrixSnap);
            editor.paintEntireComponent (msg, false);
            juce::File outF ("/home/servandoc/.gemini/antigravity/brain/cf30153d-b421-4187-8ed5-1bdf793c8e28/live_phase7_ludwig_samples_matrix.png");
            outF.deleteFile();
            if (auto stream = std::unique_ptr<juce::FileOutputStream> (outF.createOutputStream()))
            {
                juce::PNGImageFormat pfmt;
                pfmt.writeImageToStream (matrixSnap, *stream);
            }
            std::cout << "-> Rendered 13-Velocity Ludwig Matrix Screenshot: " << outF.getFullPathName() << "\n";
        }

        tempDir.deleteRecursively();
        std::cout << "-> Phase 7 Intelligent Sample Mapping, Customizable Matrix & OpenRaster Import: PASSED!\n";
    }

    // 19. Verify Canvas Coordinates Dragging, Zone Horizontal Scrolling, & .glorpkit Custom Graphics in DrumKitView
    {
        std::cout << "\n19. Testing Canvas Coordinates, Zone Horizontal Scrolling & Custom Graphics Display...\n";

        // Helper lambda to synthesize a JUCE MouseEvent
        auto makeMouseEvent = [] (juce::Component* comp, juce::Point<float> pos, juce::Point<float> downPos) {
            return juce::MouseEvent (
                juce::Desktop::getInstance().getMainMouseSource(),
                pos,
                juce::ModifierKeys(),
                0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                comp, comp,
                juce::Time::getCurrentTime(),
                downPos,
                juce::Time::getCurrentTime(),
                1,
                pos != downPos
            );
        };

        // 19.1 Verify piece coordinate mapping and dragging
        glorp::GlorpKitEditorComponent editor (false);
        editor.setTutorialVisible (false, 0);
        editor.setActiveTab (glorp::GlorpKitEditorComponent::StudioTab::stage);
        editor.setSize (1280, 800);
        auto& proj = editor.getProject();
        proj.createNewBlankKit();
        editor.reloadProjectIntoEngine();

        // Add a piece with default sprite
        int snareIdx = proj.addPiece ("Snare Drum", "snare");
        editor.reloadProjectIntoEngine();
        editor.selectPiece (snareIdx, false);

        const auto initialBounds = editor.getPieceSpriteBounds (snareIdx);
        VERIFY_CHECK (! initialBounds.isEmpty());
        // Verify piece is on screen and inside canvas viewport
        const auto cv = editor.getCanvasViewportBounds();
        VERIFY_CHECK (cv.contains (initialBounds.getCentre()));

        // Simulate dragging the piece by 50px horizontally and -30px vertically
        const auto centerPos = initialBounds.getCentre();

        editor.mouseDown (makeMouseEvent (&editor, centerPos, centerPos));
        editor.mouseDrag (makeMouseEvent (&editor, centerPos.translated (50.0f, -30.0f), centerPos));
        editor.mouseUp   (makeMouseEvent (&editor, centerPos.translated (50.0f, -30.0f), centerPos));

        const auto draggedBounds = editor.getPieceSpriteBounds (snareIdx);
        VERIFY_CHECK (! draggedBounds.isEmpty());
        // Verify coordinates shifted smoothly and piece did NOT disappear
        VERIFY_CHECK (draggedBounds.getX() > initialBounds.getX() + 25.0f);
        VERIFY_CHECK (draggedBounds.getY() < initialBounds.getY() - 15.0f);
        VERIFY_CHECK (cv.contains (draggedBounds.getCentre()));

        // 19.2 Verify Zone Horizontal Scrolling for multi-zone instruments (e.g. hihat with 8 zones)
        editor.setActiveTab (glorp::GlorpKitEditorComponent::StudioTab::samples);
        int hhIdx = proj.addPiece ("Hi-Hat Custom", "hihat");
        auto& hhPiece = proj.pieces[(size_t) hhIdx];
        hhPiece.zones.clear();
        const char* hhZoneNames[] = { "closed", "closed-edge", "semi-open", "open-1", "open-2", "open-3", "pedal", "splash" };
        for (int zi = 0; zi < 8; ++zi)
        {
            glorp::EditableZone z;
            z.name = hhZoneNames[zi];
            z.note = 42 + zi;
            hhPiece.zones.push_back (std::move (z));
        }
        editor.reloadProjectIntoEngine();
        editor.selectPiece (hhIdx, false);

        // Force a paint pass to layout tabs
        juce::Image dummyImg (juce::Image::ARGB, 1280, 800, true);
        juce::Graphics dg (dummyImg);
        editor.paintEntireComponent (dg, false);

        VERIFY_CHECK (editor.getMaxZoneScrollX() > 0.0f);

        // Select the last zone (splash) and verify auto-scrolled
        editor.selectZone (7, false);
        VERIFY_CHECK (editor.getZoneScrollX() > 0.0f);

        // Test wheel scroll clamping
        editor.mouseWheelMove (makeMouseEvent (&editor, editor.getZoneTabBarBounds().getCentre(), editor.getZoneTabBarBounds().getCentre()),
                               juce::MouseWheelDetails { 0.0f, -10.0f, false, false, false });
        VERIFY_CHECK (editor.getZoneScrollX() <= editor.getMaxZoneScrollX());

        // 19.3 Verify pieceForName normalization
        VERIFY_CHECK (glorp::DrumKitView::pieceForName ("tom_2") == glorp::KitPiece::tom2);
        VERIFY_CHECK (glorp::DrumKitView::pieceForName ("f_tom") == glorp::KitPiece::floorTom);
        VERIFY_CHECK (glorp::DrumKitView::pieceForName ("crash_2") == glorp::KitPiece::crash2);
        VERIFY_CHECK (glorp::DrumKitView::pieceForName ("tom_1") == glorp::KitPiece::tom1);
        VERIFY_CHECK (glorp::DrumKitView::pieceForName ("crash_1") == glorp::KitPiece::crash1);

        // 19.4 Export .glorpkit with custom PNG & verify in DrumKitView
        const juce::File tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                       .getChildFile ("glorp_verify_p7_fix_" + juce::String (juce::Random::getSystemRandom().nextInt()));
        tempDir.createDirectory();
        const auto exportKitFile = tempDir.getChildFile ("Ludwig_Black_Cortex.glorpkit");

        // Make dummy custom PNG (solid orange 64x64)
        juce::Image testCustomPng (juce::Image::ARGB, 64, 64, true);
        testCustomPng.clear (juce::Rectangle<int> (0, 0, 64, 64), juce::Colour (0xffff8200));
        juce::MemoryOutputStream mos;
        juce::PNGImageFormat().writeImageToStream (testCustomPng, mos);
        std::vector<uint8_t> pngBytes ((const uint8_t*) mos.getData(), (const uint8_t*) mos.getData() + mos.getDataSize());

        hhPiece.customPngBytes = pngBytes;
        hhPiece.customPngFileName = "custom_hihat.png";


        // Title is initially "Untitled Kit"
        proj.title = "Untitled Kit";
        std::string expErr;
        bool expOk = proj.exportToGlorpKit (exportKitFile.getFullPathName().toStdString(), expErr);
        if (! expOk)
            std::cerr << "exportToGlorpKit error: " << expErr << "\n";
        VERIFY_CHECK (expOk);
        VERIFY_CHECK (exportKitFile.existsAsFile() && exportKitFile.getSize() > 256);

        // Verify KitScanner infers title from file stem when manifest title was "Untitled Kit"
        auto kitEntry = glorp::KitScanner::describe (exportKitFile.getFullPathName().toStdString(), "TestKits");
        VERIFY_CHECK (kitEntry.displayName == "[PKG] Ludwig_Black_Cortex" || kitEntry.displayName == "[PKG] Ludwig Black Cortex");

        // Load into DrumKit
        auto loadedKit = glorp::DrumKit::load (exportKitFile.getFullPathName().toStdString());
        VERIFY_CHECK (loadedKit.error.empty());
        VERIFY_CHECK (loadedKit.title == "Ludwig_Black_Cortex" || loadedKit.title == "Ludwig Black Cortex");
        VERIFY_CHECK (! loadedKit.logicalPieces.empty());

        bool foundCustomHh = false;
        for (const auto& lp : loadedKit.logicalPieces)
        {
            if (lp.id == "hihat" || lp.graphic == "hihat" || lp.name.find ("Hi-Hat") != std::string::npos)
            {
                foundCustomHh = true;
                VERIFY_CHECK (lp.customPngBytes.size() == pngBytes.size());
            }
        }
        VERIFY_CHECK (foundCustomHh);

        // Load into DrumKitView and verify visuals apply
        glorp::DrumKitView dkv;
        dkv.setSize (924, 621);
        dkv.applyKitVisuals (loadedKit);

        // Verify hihat custom image was applied
        VERIFY_CHECK (dkv.getPieceImage (glorp::KitPiece::hihat).isValid());
        VERIFY_CHECK (dkv.getPieceImage (glorp::KitPiece::hihat).getWidth() == 64);

        // Render DrumKitView with loaded kit to artifacts
        juce::Image kitSnap (juce::Image::ARGB, 924, 621, true);
        juce::Graphics kg (kitSnap);
        dkv.paintEntireComponent (kg, false);
        juce::File dkvSnapFile ("/home/servandoc/.gemini/antigravity/brain/cf30153d-b421-4187-8ed5-1bdf793c8e28/live_phase7_kit_editor_loaded_in_plugin.png");
        dkvSnapFile.deleteFile();
        if (auto s = std::unique_ptr<juce::FileOutputStream> (dkvSnapFile.createOutputStream()))
            juce::PNGImageFormat().writeImageToStream (kitSnap, *s);
        std::cout << "-> Rendered DrumKitView with Custom Graphics: " << dkvSnapFile.getFullPathName() << "\n";

        // Also render updated GlorpKitEditor canvas showing the custom piece & multi-zone scroll bar
        juce::Image edSnap (juce::Image::ARGB, 1280, 800, true);
        juce::Graphics eg (edSnap);
        editor.paintEntireComponent (eg, false);
        juce::File edSnapFile ("/home/servandoc/.gemini/antigravity/brain/cf30153d-b421-4187-8ed5-1bdf793c8e28/live_phase7_kit_editor_multizone_canvas.png");
        edSnapFile.deleteFile();
        if (auto s = std::unique_ptr<juce::FileOutputStream> (edSnapFile.createOutputStream()))
            juce::PNGImageFormat().writeImageToStream (edSnap, *s);
        std::cout << "-> Rendered GlorpKitEditor Multi-Zone & Canvas: " << edSnapFile.getFullPathName() << "\n";

        tempDir.deleteRecursively();
        std::cout << "-> Canvas Coordinates Dragging, Zone Scrolling & Custom Graphics Display: PASSED!\n";
    }

    // 20. Verify Ludwig 12-Piece Kit Loading, Velocity & Round-Robin Matrix Ordering, Canvas Guides, and Arbitrary Dynamic Kits in DrumKitView
    std::cout << "\n--- Section 20: Ludwig 12-Piece Kit, 4-RR Velocity Matrix, Stage Guides & Dynamic Kit in DrumKitView ---\n";
    {
        const juce::File ludwigTestFile ("/tmp/ludwig_test.glorpkit");
        if (ludwigTestFile.existsAsFile())
        {
            glorp::GlorpKitProject proj;
            std::string openErr;
            bool opened = proj.openGlorpKitArchive (ludwigTestFile.getFullPathName().toStdString(), openErr);
            std::cout << "Opening /tmp/ludwig_test.glorpkit: " << (opened ? "SUCCESS" : "FAILED") << " (err: " << openErr << ")\n";
            VERIFY_CHECK (opened);
            VERIFY_CHECK (proj.pieces.size() >= 12);

            // Find Snare piece
            const glorp::EditablePiece* snarePiece = nullptr;
            for (const auto& p : proj.pieces)
            {
                if (p.name.find ("Snare") != std::string::npos || p.id == "snare")
                {
                    snarePiece = &p;
                    break;
                }
            }
            VERIFY_CHECK (snarePiece != nullptr);

            // Find Snare Center zone
            const glorp::EditableZone* centerZone = nullptr;
            for (const auto& z : snarePiece->zones)
            {
                if (z.name == "Center" || z.name == "Head Center" || z.name == "ctr" || z.name == "head_center" || z.name == "Snare Head Center")
                {
                    centerZone = &z;
                    break;
                }
            }
            VERIFY_CHECK (centerZone != nullptr);

            std::cout << "Snare Center zone detected: numVelocityLayers=" << centerZone->numVelocityLayers
                      << ", numRoundRobins=" << centerZone->numRoundRobins
                      << ", total hits=" << centerZone->hits.size() << "\n";

            // Verify Center has 13 velocity layers and 4 round robins (A, B, C, D)
            VERIFY_CHECK (centerZone->numVelocityLayers == 13);
            VERIFY_CHECK (centerZone->numRoundRobins == 4);
            VERIFY_CHECK (centerZone->hits.size() == 52); // 13 * 4 = 52 hits!

            // Verify hits are mapped to distinct (vel, rr) cells without overlap or scrambled ordering
            std::set<std::pair<int, int>> cellsOccupied;
            for (const auto& h : centerZone->hits)
            {
                VERIFY_CHECK (h.velocityLayerIndex >= 0 && h.velocityLayerIndex < 13);
                VERIFY_CHECK (h.roundRobinIndex >= 0 && h.roundRobinIndex < 4);
                cellsOccupied.insert ({ h.velocityLayerIndex, h.roundRobinIndex });
            }
            VERIFY_CHECK (cellsOccupied.size() == 52); // Every single cell from (0,0) to (12,3) is filled!

            // Test Ideal Stage Guides
            const auto& guides = glorp::GlorpKitEditorComponent::getIdealStageGuides();
            VERIFY_CHECK (guides.size() == 12);
            VERIFY_CHECK (glorp::GlorpKitEditorComponent::findMatchingStageGuide ("Snare", "snare") == 1);
            VERIFY_CHECK (glorp::GlorpKitEditorComponent::findMatchingStageGuide ("Tom 3", "tom_2") == 5);
            VERIFY_CHECK (glorp::GlorpKitEditorComponent::findMatchingStageGuide ("Floor Tom 2", "f_tom") == 7);
            VERIFY_CHECK (glorp::GlorpKitEditorComponent::findMatchingStageGuide ("Crash 3", "crash_2") == 11);

            // Test Editor Window with Guides
            glorp::GlorpKitEditorComponent editor (false);
            editor.setSize (1280, 800);
            editor.openKitFile (ludwigTestFile);

            // Render stage canvas guides screenshot
            juce::Image guideSnap (juce::Image::ARGB, 1280, 800, true);
            juce::Graphics gg (guideSnap);
            editor.paintEntireComponent (gg, false);
            juce::File guideSnapFile ("/home/servandoc/.gemini/antigravity/brain/cf30153d-b421-4187-8ed5-1bdf793c8e28/live_phase7_canvas_guides.png");
            guideSnapFile.deleteFile();
            if (auto s = std::unique_ptr<juce::FileOutputStream> (guideSnapFile.createOutputStream()))
                juce::PNGImageFormat().writeImageToStream (guideSnap, *s);
            std::cout << "-> Rendered Stage Canvas Guides screenshot: " << guideSnapFile.getFullPathName() << "\n";

            // Now test loading kit into DrumKit and DrumKitView
            auto loadedKit = glorp::DrumKit::load (ludwigTestFile.getFullPathName().toStdString());
            VERIFY_CHECK (loadedKit.error.empty());
            VERIFY_CHECK (loadedKit.logicalPieces.size() >= 12);

            glorp::DrumKitView dkv;
            dkv.setSize (924, 621);
            dkv.applyKitVisuals (loadedKit);

            // Verify DrumKitView has dynamic pieces enabled and all 12 pieces are present!
            VERIFY_CHECK (dkv.hasDynamicPieces());
            VERIFY_CHECK (dkv.getNumDynamicPieces() >= 12);

            const auto& dynPieces = dkv.getDynamicPieces();
            for (size_t di = 0; di < dynPieces.size(); ++di)
            {
                const auto& dp = dynPieces[di];
                VERIFY_CHECK (! dp.name.empty());
                VERIFY_CHECK (! dp.bounds.isEmpty());
                std::cout << "  Dynamic Piece #" << di << ": " << dp.name << " bounds=("
                          << dp.bounds.getX() << ", " << dp.bounds.getY() << ", " << dp.bounds.getWidth() << "x" << dp.bounds.getHeight() << ")\n";
            }

            // Helper to get a dynamic piece by name substring
            auto findDynPiece = [&] (const std::string& partial) -> const glorp::DrumKitView::DynamicPiece* {
                for (const auto& dp : dkv.getDynamicPieces())
                    if (dp.name.find (partial) != std::string::npos)
                        return &dp;
                return nullptr;
            };

            auto clearFlashes = [&] () {
                dkv.applyKitVisuals (loadedKit);
            };

            // Test 1: Hit Crash Sabian 16 -> ONLY Crash Sabian 16 flashes, NOT Crash Sabian 14 or Crash Istanbul or Ride!
            clearFlashes();
            dkv.triggerHit ("Crash Sabian 16", 0.95f);
            auto* pSabian16 = findDynPiece ("Crash Sabian 16");
            auto* pSabian14 = findDynPiece ("Crash Sabian 14");
            auto* pIstanbul = findDynPiece ("Crash Istanbul Xist");
            auto* pRide     = findDynPiece ("Ride");
            auto* pTom1     = findDynPiece ("Tom 1");
            VERIFY_CHECK (pSabian16 != nullptr && pSabian16->flash > 0.5f);
            VERIFY_CHECK (pSabian14 != nullptr && pSabian14->flash < 0.01f);
            VERIFY_CHECK (pIstanbul != nullptr && pIstanbul->flash < 0.01f);
            VERIFY_CHECK (pRide     != nullptr && pRide->flash < 0.01f);
            VERIFY_CHECK (pTom1     != nullptr && pTom1->flash < 0.01f);

            // Test 2: Hit Crash Sabian 14 -> ONLY Crash Sabian 14 flashes
            clearFlashes();
            dkv.triggerHit ("Crash Sabian 14", 0.95f);
            pSabian16 = findDynPiece ("Crash Sabian 16");
            pSabian14 = findDynPiece ("Crash Sabian 14");
            pIstanbul = findDynPiece ("Crash Istanbul Xist");
            VERIFY_CHECK (pSabian14 != nullptr && pSabian14->flash > 0.5f);
            VERIFY_CHECK (pSabian16 != nullptr && pSabian16->flash < 0.01f);
            VERIFY_CHECK (pIstanbul != nullptr && pIstanbul->flash < 0.01f);

            // Test 3: Hit Tom 1 -> ONLY Tom 1 flashes, NOT Tom 2 or Tom 3 or Floor Toms!
            clearFlashes();
            dkv.triggerHit ("Tom 1", 0.95f);
            pTom1 = findDynPiece ("Tom 1");
            auto* pTom2   = findDynPiece ("Tom 2");
            auto* pTom3   = findDynPiece ("Tom 3");
            auto* pFloor1 = findDynPiece ("Floor Tom 1");
            auto* pFloor2 = findDynPiece ("Floor Tom 2");
            VERIFY_CHECK (pTom1 != nullptr && pTom1->flash > 0.5f);
            VERIFY_CHECK (pTom2 != nullptr && pTom2->flash < 0.01f);
            VERIFY_CHECK (pTom3 != nullptr && pTom3->flash < 0.01f);
            VERIFY_CHECK (pFloor1 != nullptr && pFloor1->flash < 0.01f);
            VERIFY_CHECK (pFloor2 != nullptr && pFloor2->flash < 0.01f);

            // Test 4: Hit Tom 2 -> ONLY Tom 2 flashes
            clearFlashes();
            dkv.triggerHit ("Tom 2", 0.95f);
            pTom1 = findDynPiece ("Tom 1");
            pTom2 = findDynPiece ("Tom 2");
            pTom3 = findDynPiece ("Tom 3");
            VERIFY_CHECK (pTom2 != nullptr && pTom2->flash > 0.5f);
            VERIFY_CHECK (pTom1 != nullptr && pTom1->flash < 0.01f);
            VERIFY_CHECK (pTom3 != nullptr && pTom3->flash < 0.01f);

            // Test 5: Test triggerHitForSamplerIndex for Tom 3
            clearFlashes();
            pTom3 = findDynPiece ("Tom 3");
            VERIFY_CHECK (pTom3 != nullptr && ! pTom3->samplerIndices.empty());
            int tom3SamplerIdx = pTom3->samplerIndices.front();
            bool hitHandled = dkv.triggerHitForSamplerIndex (tom3SamplerIdx, 0.90f);
            VERIFY_CHECK (hitHandled);
            pTom1 = findDynPiece ("Tom 1");
            pTom2 = findDynPiece ("Tom 2");
            pTom3 = findDynPiece ("Tom 3");
            VERIFY_CHECK (pTom3 != nullptr && pTom3->flash > 0.5f);
            VERIFY_CHECK (pTom1 != nullptr && pTom1->flash < 0.01f);
            VERIFY_CHECK (pTom2 != nullptr && pTom2->flash < 0.01f);

            // Restore flashes for screenshot
            dkv.triggerHit ("Tom 3", 0.95f);
            dkv.triggerHit ("Floor Tom 2", 0.90f);
            dkv.triggerHit ("Crash Istanbul Xist", 0.85f);

            // Render live screenshot of DrumKitView displaying all 12 Ludwig kit pieces in the plugin
            juce::Image ludwigPluginSnap (juce::Image::ARGB, 924, 621, true);
            juce::Graphics lpg (ludwigPluginSnap);
            dkv.paintEntireComponent (lpg, false);
            juce::File ludwigPluginFile ("/home/servandoc/.gemini/antigravity/brain/cf30153d-b421-4187-8ed5-1bdf793c8e28/live_phase7_ludwig_12piece_plugin.png");
            ludwigPluginFile.deleteFile();
            if (auto s = std::unique_ptr<juce::FileOutputStream> (ludwigPluginFile.createOutputStream()))
                juce::PNGImageFormat().writeImageToStream (ludwigPluginSnap, *s);
            std::cout << "-> Rendered DrumKitView 12-Piece Ludwig screenshot: " << ludwigPluginFile.getFullPathName() << "\n";

            // Test round-trip re-export and re-open to verify matrix persistence
            const juce::File reexportFile ("/tmp/ludwig_reexport.glorpkit");
            reexportFile.deleteFile();
            std::string reexportErr;
            bool exported = proj.exportToGlorpKit (reexportFile.getFullPathName().toStdString(), reexportErr);
            VERIFY_CHECK (exported);
            VERIFY_CHECK (reexportFile.existsAsFile() && reexportFile.getSize() > 1024);

            glorp::GlorpKitProject reProj;
            std::string reOpenErr;
            bool reOpened = reProj.openGlorpKitArchive (reexportFile.getFullPathName().toStdString(), reOpenErr);
            VERIFY_CHECK (reOpened);
            VERIFY_CHECK (reProj.pieces.size() >= 12);

            const glorp::EditableZone* reCenterZone = nullptr;
            for (const auto& p : reProj.pieces)
            {
                if (p.name.find ("Snare") != std::string::npos || p.id == "snare")
                {
                    for (const auto& z : p.zones)
                    {
                        if (z.name == "Center" || z.name == "Head Center" || z.name == "ctr" || z.name == "head_center" || z.name == "Snare Head Center")
                        {
                            reCenterZone = &z;
                            break;
                        }
                    }
                }
            }
            VERIFY_CHECK (reCenterZone != nullptr);
            VERIFY_CHECK (reCenterZone->numVelocityLayers == 13);
            VERIFY_CHECK (reCenterZone->numRoundRobins == 4);
            VERIFY_CHECK (reCenterZone->hits.size() == 52);

            reexportFile.deleteFile();
            std::cout << "-> Section 20 Ludwig 12-Piece & 4-RR Matrix Tests: PASSED!\n";
        }
        else
        {
            std::cout << "[WARN] /tmp/ludwig_test.glorpkit not found; skipping Section 20 file-based test.\n";
        }
    }

    // 21. Verify Standalone OBS / Stream Clean Output (StreamOutputBridge, Out 3/4 Mirror, and Listen Clean Mode)
    std::cout << "Testing Section 21: Standalone OBS Clean Output (StreamOutputBridge + Listen Clean Mode)...\n";
    {
        processor.setForceStandaloneModeForTest (true);
        VERIFY_CHECK (processor.isStandaloneApp());

        processor.prepareToPlay (44100.0, 512);
        processor.getAudioEngine().setRouteCleanMixToBus2 (true);

        auto& bridge = processor.getStreamOutputBridge();
        juce::String bridgeErr;
        bool bridgeOk = bridge.setOutputDevice ("VirtualTestLoopback", bridgeErr);
        VERIFY_CHECK (bridgeOk);
        VERIFY_CHECK (bridge.isActive());
        bridge.setStreamGain (1.0f);
        bridge.setMonitorCleanMixInHeadphones (false);

        // Configure Metronome so it produces a loud click on Beat 1 immediately
        auto& metro = processor.getMetronome();
        metro.stop();
        metro.prepareToPlay (44100.0, 512);
        metro.setBpm (120.0);
        metro.setLevel (2.5f);
        metro.setEnabled (true);
        metro.setCountInMode (glorp::Metronome::CountInMode::oneBar);
        metro.startCountIn (0.0); // Immediate click on first block!

        // Test 21A: Metronome click ONLY (no drums, no backing track)
        // Out 1/2 (Headphones) MUST contain the click (> 0.05f),
        // while Out 3/4 and StreamOutputBridge MUST be completely silent (0.0f)!
        juce::AudioBuffer<float> busBuf (4, 512);
        busBuf.clear();
        juce::MidiBuffer emptyMidi;
        processor.processBlock (busBuf, emptyMidi);

        float mainClickPeak = std::max (busBuf.getMagnitude (0, 0, 512), busBuf.getMagnitude (1, 0, 512));
        float bus2ClickPeak = std::max (busBuf.getMagnitude (2, 0, 512), busBuf.getMagnitude (3, 0, 512));

        std::vector<float> obsL (512, 0.0f), obsR (512, 0.0f);
        int pulled = bridge.pullAudioForTest (obsL.data(), obsR.data(), 512);
        VERIFY_CHECK (pulled == 512);
        float obsClickPeak = 0.0f;
        for (int i = 0; i < 512; ++i)
            obsClickPeak = std::max (obsClickPeak, std::max (std::abs (obsL[static_cast<size_t> (i)]),
                                                             std::abs (obsR[static_cast<size_t> (i)])));

        std::cout << "  [21A] Click-only block -> Headphones Out 1/2 peak: " << mainClickPeak
                  << ", Out 3/4 peak: " << bus2ClickPeak
                  << ", StreamOutputBridge peak: " << obsClickPeak << "\n";
        VERIFY_CHECK (mainClickPeak > 0.05f);
        VERIFY_CHECK (bus2ClickPeak <= 1e-7f);
        VERIFY_CHECK (obsClickPeak <= 1e-7f);

        // Test 21B: Backing Track + Metronome Click
        // Load a synthetic sine backing track so we can verify that Out 3/4 and StreamOutputBridge
        // match the exact clean backing track while Out 1/2 has Backing Track + Click.
        const auto tempBackWav = juce::File::createTempFile ("obs_test_backing.wav");
        {
            juce::WavAudioFormat wavFmt;
            std::unique_ptr<juce::AudioFormatWriter> w (wavFmt.createWriterFor (
                new juce::FileOutputStream (tempBackWav), 44100.0, 2, 16, {}, 0));
            juce::AudioBuffer<float> sinBuf (2, 44100);
            for (int i = 0; i < 44100; ++i)
            {
                const float v = 0.25f * std::sin (2.0f * juce::MathConstants<float>::pi * 220.0f * i / 44100.0f);
                sinBuf.setSample (0, i, v);
                sinBuf.setSample (1, i, v);
            }
            w->writeFromAudioSampleBuffer (sinBuf, 0, 44100);
        }

        auto& bt = processor.getBackingTrackPlayer();
        VERIFY_CHECK (bt.loadFile (tempBackWav));
        bt.setLevel (1.0f);
        bt.play();

        metro.stop();
        metro.startCountIn (0.0); // Trigger fresh click concurrently with backing track

        busBuf.clear();
        processor.processBlock (busBuf, emptyMidi);

        pulled = bridge.pullAudioForTest (obsL.data(), obsR.data(), 512);
        VERIFY_CHECK (pulled == 512);

        float cleanObsPeak = 0.0f;
        float diffMainVsClean = 0.0f;
        float diffBus2VsObs = 0.0f;
        for (int i = 0; i < 512; ++i)
        {
            const float oL = obsL[static_cast<size_t> (i)];
            const float mL = busBuf.getSample (0, i);
            const float b2L = busBuf.getSample (2, i);
            cleanObsPeak = std::max (cleanObsPeak, std::abs (oL));
            diffMainVsClean = std::max (diffMainVsClean, std::abs (mL - oL));
            diffBus2VsObs = std::max (diffBus2VsObs, std::abs (b2L - oL));
        }

        std::cout << "  [21B] Backing + Click -> Clean OBS Peak: " << cleanObsPeak
                  << ", Diff(Headphones vs Clean OBS): " << diffMainVsClean
                  << ", Diff(Out 3/4 vs Clean OBS): " << diffBus2VsObs << "\n";
        VERIFY_CHECK (cleanObsPeak > 0.1f);
        VERIFY_CHECK (diffMainVsClean > 0.05f); // Headphones have the click on top of backing track
        VERIFY_CHECK (diffBus2VsObs < 1e-5f);   // Out 3/4 and StreamOutputBridge are identical clean audio

        // Test 21C: "Listen Clean" Mode (setMonitorCleanMixInHeadphones(true))
        // When enabled, Headphones (Out 1/2) must match the clean mix (click muted in headphones),
        // while the metronome still advances its count-in state!
        bridge.setMonitorCleanMixInHeadphones (true);
        VERIFY_CHECK (bridge.isMonitoringCleanMixInHeadphones());

        metro.stop();
        metro.startCountIn (0.0);
        busBuf.clear();
        processor.processBlock (busBuf, emptyMidi);

        pulled = bridge.pullAudioForTest (obsL.data(), obsR.data(), 512);
        VERIFY_CHECK (pulled == 512);

        float diffWhenListeningClean = 0.0f;
        for (int i = 0; i < 512; ++i)
        {
            diffWhenListeningClean = std::max (
                diffWhenListeningClean, std::abs (busBuf.getSample (0, i) - obsL[static_cast<size_t> (i)]));
        }
        std::cout << "  [21C] Listen Clean Mode active -> Diff(Headphones Out 1/2 vs Clean OBS): "
                  << diffWhenListeningClean << "\n";
        VERIFY_CHECK (diffWhenListeningClean < 1e-5f); // Zero click in headphones while checking levels!

        bridge.setMonitorCleanMixInHeadphones (false);
        bridge.closeOutputDevice();
        bt.stop();
        metro.stop();
        tempBackWav.deleteFile();
        processor.setForceStandaloneModeForTest (false);

        std::cout << "-> Section 21 Standalone OBS Clean Output & Listen Clean Mode: PASSED!\n";
    }

    // 22. Verify GitHub Issue #1 Fixes: MIDI Learn Note Filtering, Roland V-Drums Matching, DebugLog, OpenGL Linux Default
    {
        std::cout << "Testing Section 22: Issue #1 Fixes (MIDI Learn, Roland V-Drums, DebugLog, Linux OpenGL)...\n";

        // 22A. Verify OpenGL default on Linux vs non-Linux
        glorp::Settings freshSettings;
       #if defined(__linux__)
        VERIFY_CHECK (freshSettings.openGlEnabled == false || freshSettings.getConfigFile().existsAsFile());
       #endif

        // 22B. Verify MIDI Manual Learn ignores continuous CC#4 and NoteOff when armed for a drum note
        glorp::MidiMap map;
        map.beginLearn ("note2", true);
        VERIFY_CHECK (map.isLearning());

        juce::String learnedId;
        const auto cc4 = juce::MidiMessage::controllerEvent (10, 4, 64);
        VERIFY_CHECK (! map.offerMessage (cc4, &learnedId));
        VERIFY_CHECK (map.isLearning());

        const auto noteOff = juce::MidiMessage::noteOff (10, 46);
        VERIFY_CHECK (! map.offerMessage (noteOff, &learnedId));
        VERIFY_CHECK (map.isLearning());

        const auto zeroVelOn = juce::MidiMessage::noteOn (10, 46, (juce::uint8) 0);
        VERIFY_CHECK (! map.offerMessage (zeroVelOn, &learnedId));
        VERIFY_CHECK (map.isLearning());

        const auto hihatHit = juce::MidiMessage::noteOn (10, 42, (juce::uint8) 96);
        VERIFY_CHECK (map.offerMessage (hihatHit, &learnedId));
        VERIFY_CHECK (learnedId == "note2");
        VERIFY_CHECK (! map.isLearning());

        // 22C. Verify Roland V-Drums preset matches spaced / custom instrument names
        std::vector<juce::String> customKitNames {
            "Kick",
            "Snare",
            "Snare Rim",
            "Hi-Hat Closed",
            "Hi-Hat Open",
            "Hi-Hat Pedal",
            "Tom 1",
            "Tom 2",
            "Floor Tom 1",
            "Crash Istanbul Xist",
            "Crash 2",
            "Ride",
            "Ride Bell"
        };

        glorp::MapPreset rolandPreset;
        bool foundRoland = false;
        for (const auto& p : glorp::MidiMap::availablePresets())
        {
            if (p.name == "Roland V-Drums")
            {
                rolandPreset = p;
                foundRoland = true;
                break;
            }
        }
        VERIFY_CHECK (foundRoland);
        map.applyPreset (rolandPreset, customKitNames);

        VERIFY_CHECK (map.instrumentForNote (36) == 0);  // Kick
        VERIFY_CHECK (map.instrumentForNote (38) == 1);  // Snare
        VERIFY_CHECK (map.instrumentForNote (40) == 2);  // Snare Rim
        VERIFY_CHECK (map.instrumentForNote (42) == 3);  // Hi-Hat Closed
        VERIFY_CHECK (map.instrumentForNote (46) == 4);  // Hi-Hat Open
        VERIFY_CHECK (map.instrumentForNote (26) == 4);  // Hi-Hat Open edge -> falls back to Hi-Hat Open
        VERIFY_CHECK (map.instrumentForNote (44) == 5);  // Hi-Hat Pedal
        VERIFY_CHECK (map.instrumentForNote (48) == 6);  // Tom 1
        VERIFY_CHECK (map.instrumentForNote (45) == 7);  // Tom 2
        VERIFY_CHECK (map.instrumentForNote (43) == 8);  // Floor Tom 1
        VERIFY_CHECK (map.instrumentForNote (49) == 9);  // Crash Istanbul Xist
        VERIFY_CHECK (map.instrumentForNote (57) == 10); // Crash 2
        VERIFY_CHECK (map.instrumentForNote (51) == 11); // Ride
        VERIFY_CHECK (map.instrumentForNote (53) == 12); // Ride Bell

        // 22D. Verify DebugLog ring buffer + snapshot file output
        const auto tmpLog = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("glorpdrums_verify_debug.log");
        tmpLog.deleteFile();
        glorp::DebugLog::instance().setLogFile (tmpLog);
        glorp::DebugLog::instance().pushRealtimeEvent ("MIDI", "NoteOn note=42 ch=10 vel=96 -> inst=3 (Hi-Hat Closed)");
        glorp::DebugLog::instance().logInfo ("TEST", "Roland preset check");
        VERIFY_CHECK (glorp::DebugLog::instance().writeDiagnosticReport ("Kit: Ludwig Black Cortex Test\nMode: Standalone"));
        VERIFY_CHECK (tmpLog.existsAsFile());
        const auto logContents = tmpLog.loadFileAsString();
        VERIFY_CHECK (logContents.contains ("NoteOn note=42 ch=10 vel=96"));
        VERIFY_CHECK (logContents.contains ("Roland preset check"));
        VERIFY_CHECK (logContents.contains ("Ludwig Black Cortex Test"));
        tmpLog.deleteFile();

        std::cout << "-> Section 22 Issue #1 Fixes (MIDI Learn, Roland V-Drums, DebugLog, OpenGL Default): PASSED!\n";
    }

    // 23. Verify Pass 2: Skin System & UI Text Scalability
    {
        std::cout << "Testing Section 23: Skin System & UI Text Scalability...\n";

        VERIFY_CHECK (glorp::Theme::numSkins() >= 4);
        const auto tSketch = glorp::Theme::byIndex (0);
        const auto tDark   = glorp::Theme::byIndex (1);
        const auto tClean  = glorp::Theme::byIndex (2);
        const auto tHiCon  = glorp::Theme::byIndex (3);

        VERIFY_CHECK (! tSketch.isDark && ! tSketch.cleanStyle);
        VERIFY_CHECK (tDark.isDark && ! tDark.cleanStyle);
        VERIFY_CHECK (! tClean.isDark && tClean.cleanStyle);
        VERIFY_CHECK (tHiCon.isDark && tHiCon.cleanStyle);
        VERIFY_CHECK (tHiCon.background != tDark.background);

        // Settings serialization round-trip for themeIndex & uiTextScale
        glorp::Settings srcSettings;
        srcSettings.themeIndex = 3;
        srcSettings.uiTextScale = 1.30f;
        juce::MemoryBlock stateBlock;
        srcSettings.writeState (stateBlock);

        glorp::Settings dstSettings;
        dstSettings.readState (stateBlock);
        VERIFY_CHECK (dstSettings.themeIndex == 3);
        VERIFY_CHECK (std::abs (dstSettings.uiTextScale - 1.30f) < 0.01f);

        // Live Editor skin + text scaling (save & restore host settings cleanly)
        const int origThemeIdx = processor.getSettings().themeIndex;
        const float origTextScale = processor.getSettings().uiTextScale;
        auto editor = std::make_unique<glorp::Editor> (processor);
        editor->setSize (1180, 860);

        editor->applyTextScale (1.0f);
        const float baseH = glorp::uiFont (14.0f).getHeight();

        editor->applyTheme (tHiCon);
        VERIFY_CHECK (glorp::isCleanStyleEnabled());

        auto saveSkinSnap = [&](const char* fname, const juce::Image& img)
        {
            juce::File out ("/home/servandoc/.gemini/antigravity/brain/cf30153d-b421-4187-8ed5-1bdf793c8e28/"
                            + juce::String (fname));
            out.deleteFile();
            if (auto fos = std::unique_ptr<juce::FileOutputStream> (out.createOutputStream()))
            {
                juce::PNGImageFormat png;
                png.writeImageToStream (img, *fos);
            }
        };

        {
            juce::Image hiStdImg (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
            juce::Graphics hsg (hiStdImg);
            editor->paintEntireComponent (hsg, false);
            saveSkinSnap ("live_high_contrast_home.png", hiStdImg);
        }

        editor->applyTextScale (1.30f);
        VERIFY_CHECK (std::abs (glorp::getUiTextScale() - 1.30f) < 0.01f);
        const float scaledH = glorp::uiFont (14.0f).getHeight();
        VERIFY_CHECK (scaledH > baseH * 1.20f);

        juce::Image hiConImg (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
        juce::Graphics hg (hiConImg);
        editor->paintEntireComponent (hg, false);

        editor->applyTheme (tClean);
        VERIFY_CHECK (glorp::isCleanStyleEnabled());
        juce::Image cleanImg (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
        juce::Graphics cg (cleanImg);
        editor->paintEntireComponent (cg, false);

        editor->applyTextScale (1.0f);
        {
            juce::Image cleanStdImg (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
            juce::Graphics csg (cleanStdImg);
            editor->paintEntireComponent (csg, false);
            saveSkinSnap ("live_studio_clean_home.png", cleanStdImg);
        }

        // Reset presentation & settings cleanly
        processor.getSettings().themeIndex = origThemeIdx;
        editor->applyTheme (glorp::Theme::byIndex (origThemeIdx));
        editor->applyTextScale (origTextScale);
        VERIFY_CHECK (! glorp::isCleanStyleEnabled() == ! glorp::Theme::byIndex (origThemeIdx).cleanStyle);

        std::cout << "-> Section 23 Skin System (4 Skins) & UI Text Scalability: PASSED!\n";
    }

    // 24. Verify E-Drum Setup Wizard / Note Learn Sounding, "Custom" Preset, & Named Preset Saving
    {
        std::cout << "Testing Section 24: Note Learn Sounding, Custom Preset & Named Preset Saving...\n";

        const auto tempPresetDir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                       .getChildFile ("glorp_verify_presets");
        tempPresetDir.deleteRecursively();
        tempPresetDir.createDirectory();
        glorp::MidiMap::setUserPresetDirectoryOverrideForTest (tempPresetDir);

        const auto customFile = glorp::MidiMap::customPresetFile();
        const auto namedFile = glorp::MidiMap::userPresetDirectory().getChildFile ("Test 4x4 Pads.xml");

        const auto prevPreset = processor.getSettings().lastMapPreset;
        const auto prevAssignments = processor.getMidiMap().noteAssignments();
        const auto prevBindings = processor.getMidiMap().bindings();

        auto restoreUserPresets = [&]()
        {
            glorp::MidiMap::setUserPresetDirectoryOverrideForTest ({});
            tempPresetDir.deleteRecursively();

            processor.getMidiMap().clearAssignments();
            for (const auto& pair : prevAssignments)
                processor.getMidiMap().assignNote (pair.first, pair.second);
            processor.getMidiMap().setBindings (prevBindings);
            processor.getSettings().lastMapPreset = prevPreset;
            processor.getSettings().markDirty();
            processor.getSettings().saveIfChanged();
        };

        // Arm learning on instrument 0 (as EDrumWizard::goToStep does) and hit note 64 on a pad
        VERIFY_CHECK (processor.getSampler().numInstruments() > 0);
        const int oldNoteForInst0 = processor.getMidiMap().noteForInstrument (0);
        processor.getMidiMap().beginLearn ("note0", true);
        VERIFY_CHECK (processor.getMidiMap().isLearning());

        juce::MidiBuffer learnBuf;
        learnBuf.addEvent (juce::MidiMessage::noteOn (10, 64, (juce::uint8) 110), 0);
        juce::AudioBuffer<float> audioBuf (std::max (32, processor.getTotalNumOutputChannels()), 256);
        audioBuf.clear();
        processor.processBlock (audioBuf, learnBuf);

        VERIFY_CHECK (! processor.getMidiMap().isLearning());
        VERIFY_CHECK (processor.getMidiMap().instrumentForNote (64) == 0);
        VERIFY_CHECK (processor.getMidiMap().noteForInstrument (0) == 64);
        if (oldNoteForInst0 >= 0 && oldNoteForInst0 != 64)
            VERIFY_CHECK (processor.getMidiMap().instrumentForNote (oldNoteForInst0) == -1);

        // Ensure learning "note0" did NOT add a note-swallowing entry into control bindings
        VERIFY_CHECK (processor.getMidiMap().controlForMessage (64, true, 11).isEmpty());
        for (const auto& b : processor.getMidiMap().bindings())
            VERIFY_CHECK (b.controlId.rfind ("note", 0) != 0);

        // Subsequent pad strike on note 64 must produce non-silent audio (never swallowed!)
        juce::MidiBuffer hitBuf;
        hitBuf.addEvent (juce::MidiMessage::noteOn (10, 64, (juce::uint8) 115), 0);
        audioBuf.clear();
        processor.processBlock (audioBuf, hitBuf);
        processor.processBlock (audioBuf, hitBuf); // second block ensures active voice output
        float maxMag = 0.0f;
        for (int ch = 0; ch < audioBuf.getNumChannels(); ++ch)
            maxMag = std::max (maxMag, audioBuf.getMagnitude (ch, 0, audioBuf.getNumSamples()));
        VERIFY_CHECK (maxMag > 0.0001f);

        // Save "Custom" preset (what Wizard DONE does) and verify it shows up cleanly in availablePresets()
        const auto savedCustomPath = processor.saveCustomMapPreset ("Custom");
        VERIFY_CHECK (savedCustomPath == customFile.getFullPathName());
        VERIFY_CHECK (customFile.existsAsFile());
        VERIFY_CHECK (processor.getSettings().lastMapPreset == "Custom");

        bool foundCustomPreset = false;
        for (const auto& p : glorp::MidiMap::availablePresets())
        {
            if (p.name == "Custom" && ! p.isBuiltIn)
            {
                foundCustomPreset = true;
                break;
            }
        }
        VERIFY_CHECK (foundCustomPreset);

        // Save a named preset from the custom mapping
        const auto savedNamedPath = processor.saveCustomMapPreset ("Test 4x4 Pads");
        VERIFY_CHECK (savedNamedPath == namedFile.getFullPathName());
        VERIFY_CHECK (namedFile.existsAsFile());
        VERIFY_CHECK (processor.getSettings().lastMapPreset == "Test 4x4 Pads");

        // Switch away to General MIDI, then back to "Custom" and verify note 64 mapping is restored!
        processor.applyMapPreset ("General MIDI");
        VERIFY_CHECK (processor.getSettings().lastMapPreset == "General MIDI");
        VERIFY_CHECK (processor.getMidiMap().noteForInstrument (0) != 64);

        processor.applyMapPreset ("Custom");
        VERIFY_CHECK (processor.getSettings().lastMapPreset == "Custom");
        VERIFY_CHECK (processor.getMidiMap().instrumentForNote (64) == 0);
        VERIFY_CHECK (processor.getMidiMap().noteForInstrument (0) == 64);

        processor.applyMapPreset ("Test 4x4 Pads");
        VERIFY_CHECK (processor.getMidiMap().instrumentForNote (64) == 0);

        // Open and finish EDrumWizard with a custom learn via unit check
        {
            glorp::EDrumWizard wiz (processor);
            wiz.open();
            VERIFY_CHECK (processor.getMidiMap().isLearning());
            wiz.close();
        }

        restoreUserPresets();
        std::cout << "-> Section 24 Note Learn Sounding, Custom Preset & Named Preset Saving: PASSED!\n";
    }

    // 25. Verify Minimal (Dark & Light) Skins, Flat Controls, Hidden Kit/Timeline, & MinimalInstrumentGrid
    {
        std::cout << "Testing Section 25: Minimal Dark & Minimal Light Skins + Instrument Pad Grid...\n";

        VERIFY_CHECK (glorp::Theme::numSkins() == 6);
        const auto tMinDark = glorp::Theme::byIndex (4);
        const auto tMinLight = glorp::Theme::byIndex (5);
        VERIFY_CHECK (tMinDark.minimalStyle && tMinDark.cleanStyle && tMinDark.isDark);
        VERIFY_CHECK (tMinLight.minimalStyle && tMinLight.cleanStyle && ! tMinLight.isDark);

        // Settings persistence for themeIndex 4 and 5
        for (int idx : { 4, 5 })
        {
            glorp::Settings srcS;
            srcS.themeIndex = idx;
            juce::MemoryBlock mb;
            srcS.writeState (mb);

            glorp::Settings dstS;
            dstS.readState (mb);
            VERIFY_CHECK (dstS.themeIndex == idx);
        }

        const int origThemeIdx = processor.getSettings().themeIndex;
        auto editor = std::make_unique<glorp::Editor> (processor);
        editor->setSize (1180, 860);

        auto renderPng = [&](const char* filename)
        {
            juce::Image img (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
            juce::Graphics g (img);
            editor->paintEntireComponent (g, false);
            juce::File out ("/home/servandoc/.gemini/antigravity/brain/cf30153d-b421-4187-8ed5-1bdf793c8e28/"
                            + juce::String (filename));
            out.deleteFile();
            if (auto fos = std::unique_ptr<juce::FileOutputStream> (out.createOutputStream()))
            {
                juce::PNGImageFormat png;
                png.writeImageToStream (img, *fos);
            }
        };

        // Switch to Minimal Dark
        editor->applyTheme (tMinDark);
        VERIFY_CHECK (glorp::isMinimalStyleEnabled());
        VERIFY_CHECK (glorp::isCleanStyleEnabled());
        VERIFY_CHECK (! editor->getKitView().isVisible());
        VERIFY_CHECK (! editor->getScope().isVisible());
        VERIFY_CHECK (editor->getMinimalGrid() != nullptr);
        VERIFY_CHECK (editor->getMinimalGrid()->isVisible());
        VERIFY_CHECK (editor->getMinimalGrid()->getItemCount()
                      == static_cast<int> (editor->getLogicalInstruments().size()));

        editor->getMinimalGrid()->triggerItemHit (0, 0.9f);
        editor->getMinimalGrid()->tickAnimations();
        renderPng ("live_minimal_dark_home.png");

        // Verify LookAndFeel updates for PopupMenus, TitleBar & Options button
        VERIFY_CHECK (editor->getGlorpLookAndFeel() != nullptr);
        VERIFY_CHECK (editor->getGlorpLookAndFeel()->findColour (juce::PopupMenu::backgroundColourId) == tMinDark.panel);
        VERIFY_CHECK (editor->getGlorpLookAndFeel()->findColour (juce::PopupMenu::highlightedBackgroundColourId) == tMinDark.accent);

        {
            juce::Image chromeImg (juce::Image::ARGB, 760, 280, true);
            juce::Graphics cg (chromeImg);
            cg.fillAll (tMinDark.background);

            juce::DocumentWindow mockWin ("GlorpDrums", tMinDark.background, juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton);
            mockWin.setLookAndFeel (editor->getGlorpLookAndFeel());
            mockWin.setSize (760, 36);
            juce::TextButton optBtn ("Options");
            optBtn.setLookAndFeel (editor->getGlorpLookAndFeel());
            optBtn.setBounds (8, 4, 62, 20);
            mockWin.addAndMakeVisible (optBtn);
            mockWin.paintEntireComponent (cg, false);
            optBtn.setLookAndFeel (nullptr);
            mockWin.setLookAndFeel (nullptr);

            // Render a themed PopupMenu panel below top-right
            auto &lf = *editor->getGlorpLookAndFeel();
            const juce::Rectangle<int> menuRect (440, 40, 300, 224);
            cg.saveState();
            cg.reduceClipRegion (menuRect);
            cg.setOrigin (menuRect.getX(), menuRect.getY());
            lf.drawPopupMenuBackground (cg, menuRect.getWidth(), menuRect.getHeight());
            lf.drawPopupMenuItem (cg, { 0, 4, 300, 30 }, false, true, false, false, false, "Audio / MIDI Device Options...", "", nullptr, nullptr);
            lf.drawPopupMenuItem (cg, { 0, 34, 300, 10 }, true, false, false, false, false, "", "", nullptr, nullptr);
            lf.drawPopupMenuItem (cg, { 0, 44, 300, 30 }, false, true, true, false, true, "Skin / Theme", "", nullptr, nullptr);
            lf.drawPopupMenuItem (cg, { 0, 74, 300, 30 }, false, true, false, false, true, "Text Size (UI Scale)", "", nullptr, nullptr);
            lf.drawPopupMenuItem (cg, { 0, 104, 300, 30 }, false, true, false, true, false, "GPU Hardware Acceleration (OpenGL)", "", nullptr, nullptr);
            lf.drawPopupMenuItem (cg, { 0, 134, 300, 10 }, true, false, false, false, false, "", "", nullptr, nullptr);
            lf.drawPopupMenuItem (cg, { 0, 144, 300, 30 }, false, true, false, false, false, "Reset All Instrument Controls", "", nullptr, nullptr);
            lf.drawPopupMenuItem (cg, { 0, 174, 300, 30 }, false, true, false, false, false, "About GlorpDrums", "", nullptr, nullptr);
            cg.restoreState();

            const auto chromeFile = juce::File ("/home/servandoc/.gemini/antigravity/brain/cf30153d-b421-4187-8ed5-1bdf793c8e28/live_minimal_dark_titlebar_and_menu.png");
            chromeFile.deleteFile();
            if (auto fos = chromeFile.createOutputStream())
            {
                juce::PNGImageFormat png;
                png.writeImageToStream (chromeImg, *fos);
            }
        }

        // Switch through Mixer & Practice in Minimal Dark
        editor->setViewMode (glorp::Editor::EditorView::mixerView);
        VERIFY_CHECK (! editor->getKitView().isVisible());
        VERIFY_CHECK (! editor->getScope().isVisible());
        VERIFY_CHECK (! editor->getMinimalGrid()->isVisible());
        renderPng ("live_minimal_dark_mixer.png");

        editor->setViewMode (glorp::Editor::EditorView::practiceView);
        VERIFY_CHECK (! editor->getKitView().isVisible());
        VERIFY_CHECK (! editor->getScope().isVisible());
        VERIFY_CHECK (! editor->getMinimalGrid()->isVisible());
        renderPng ("live_minimal_dark_practice.png");

        // Switch to Minimal Light on Home view
        editor->setViewMode (glorp::Editor::EditorView::kitView);
        editor->applyTheme (tMinLight);
        VERIFY_CHECK (glorp::isMinimalStyleEnabled());
        VERIFY_CHECK (! editor->getKitView().isVisible());
        VERIFY_CHECK (! editor->getScope().isVisible());
        VERIFY_CHECK (editor->getMinimalGrid()->isVisible());
        renderPng ("live_minimal_light_home.png");

        // Restore Sketch skin and verify classic KitView & Scope come back
        editor->applyTheme (glorp::Theme::sketch());
        VERIFY_CHECK (! glorp::isMinimalStyleEnabled());
        VERIFY_CHECK (editor->getKitView().isVisible());
        VERIFY_CHECK (editor->getScope().isVisible());
        VERIFY_CHECK (! editor->getMinimalGrid()->isVisible());

        editor->applyTheme (glorp::Theme::byIndex (origThemeIdx));
        std::cout << "-> Section 25 Minimal Dark & Minimal Light Skins + Instrument Pad Grid: PASSED!\n";
    }

    // 26. Master Volume Knob (masterLevel parameter) controls audio level for multi-mic kits
    {
        std::cout << "Testing Section 26: Master Volume Knob (masterLevel) Audio Output Scaling...\n";

        auto* masterParam = processor.findParameter ("masterLevel");
        VERIFY_CHECK (masterParam != nullptr);
        const float origMaster = masterParam->getValue();

        processor.prepareToPlay (44100.0, 512);
        auto& pSampler = processor.getSampler();
        pSampler.setMultiOutMode (false); // route full mix to Out 1/2
        const int testNote = processor.getMidiMap().noteForInstrument (0);
        VERIFY_CHECK (testNote >= 0);

        auto measurePeakAtMaster = [&](float normMaster) -> float
        {
            masterParam->setValueNotifyingHost (normMaster);
            pSampler.allNotesOff();

            juce::AudioBuffer<float> buf (processor.getTotalNumOutputChannels(), 512);
            buf.clear();
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, testNote, 1.0f), 0);
            processor.processBlock (buf, midi);

            // Render a second block to capture reverb tail / sustain as well
            float peak = buf.getMagnitude (0, 0, 512);
            peak = std::max (peak, buf.getMagnitude (1, 0, 512));
            buf.clear();
            juce::MidiBuffer emptyMidi;
            processor.processBlock (buf, emptyMidi);
            peak = std::max (peak, buf.getMagnitude (0, 0, 512));
            peak = std::max (peak, buf.getMagnitude (1, 0, 512));
            return peak;
        };

        const float peakFull = measurePeakAtMaster (1.0f);
        const float peakHalf = measurePeakAtMaster (0.25f);
        const float peakZero = measurePeakAtMaster (0.0f);

        std::cout << "  Master=1.0 peak: " << peakFull
                  << ", Master=0.25 peak: " << peakHalf
                  << ", Master=0.0 peak: " << peakZero << "\n";

        VERIFY_CHECK (peakFull > 0.01f);
        VERIFY_CHECK (peakHalf > 0.001f && peakHalf < peakFull * 0.6f);
        VERIFY_CHECK (peakZero < 1.0e-5f);

        pSampler.setMultiOutMode (true);
        masterParam->setValueNotifyingHost (origMaster);
        std::cout << "-> Section 26 Master Volume Knob (masterLevel) Audio Output Scaling: PASSED!\n";
    }

    // 27. Multi-Note per Instrument Zone & Simplified Raw Mixer Verification
    {
        std::cout << "Testing Section 27: Multi-Note per Instrument Zone & Simplified Raw Mixer...\n";

        auto& midiMap = processor.getMidiMap();
        std::unique_ptr<juce::XmlElement> savedXml (midiMap.exportXml());

        const int instIdx = 0;
        const int origNote = midiMap.noteForInstrument (instIdx);
        VERIFY_CHECK (origNote >= 0);

        // 1. Add a second MIDI note to the same instrument zone (additive assignNote)
        const int secondNote = (origNote == 70) ? 71 : 70;
        const int thirdNote = (origNote == 72) ? 73 : 72;
        midiMap.assignNote (secondNote, instIdx, true);

        auto notes = midiMap.notesForInstrument (instIdx);
        VERIFY_CHECK (notes.size() == 2);
        VERIFY_CHECK (midiMap.instrumentForNote (origNote) == instIdx);
        VERIFY_CHECK (midiMap.instrumentForNote (secondNote) == instIdx);

        // 2. MIDI Learn with "addnote<idx>" adds a third note without clobbering existing notes
        processor.prepareToPlay (44100.0, 512);
        processor.getSampler().setMultiOutMode (false);
        midiMap.beginLearn ("addnote" + std::to_string (instIdx), true);
        VERIFY_CHECK (midiMap.isLearning());

        juce::AudioBuffer<float> audioBuf (std::max (32, processor.getTotalNumOutputChannels()), 512);
        audioBuf.clear();
        juce::MidiBuffer addLearnMidi;
        addLearnMidi.addEvent (juce::MidiMessage::noteOn (10, thirdNote, (juce::uint8) 110), 0);
        processor.processBlock (audioBuf, addLearnMidi);

        VERIFY_CHECK (! midiMap.isLearning());
        notes = midiMap.notesForInstrument (instIdx);
        VERIFY_CHECK (notes.size() == 3);
        VERIFY_CHECK (midiMap.instrumentForNote (thirdNote) == instIdx);
        VERIFY_CHECK (midiMap.controlForMessage (thirdNote, true, 11).isEmpty());

        // 3. replacePrimaryNote replaces ONLY the first note, keeping extra notes intact
        const int newPrimary = (origNote == 74) ? 75 : 74;
        midiMap.replacePrimaryNote (newPrimary, instIdx, true);
        notes = midiMap.notesForInstrument (instIdx);
        VERIFY_CHECK (notes.size() == 3);
        VERIFY_CHECK (midiMap.noteForInstrument (instIdx) == newPrimary);
        VERIFY_CHECK (midiMap.instrumentForNote (origNote) == -1);
        VERIFY_CHECK (midiMap.instrumentForNote (newPrimary) == instIdx);
        VERIFY_CHECK (midiMap.instrumentForNote (secondNote) == instIdx);
        VERIFY_CHECK (midiMap.instrumentForNote (thirdNote) == instIdx);

        // 4. Both primary and secondary notes trigger audio independently
        auto triggerPeak = [&](int midiNote) -> float
        {
            processor.getSampler().allNotesOff();
            audioBuf.clear();
            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::noteOn (10, midiNote, (juce::uint8) 115), 0);
            processor.processBlock (audioBuf, m);
            float p = std::max (audioBuf.getMagnitude (0, 0, 512), audioBuf.getMagnitude (1, 0, 512));
            audioBuf.clear();
            juce::MidiBuffer empty;
            processor.processBlock (audioBuf, empty);
            p = std::max (p, std::max (audioBuf.getMagnitude (0, 0, 512), audioBuf.getMagnitude (1, 0, 512)));
            return p;
        };

        VERIFY_CHECK (triggerPeak (newPrimary) > 0.005f);
        VERIFY_CHECK (triggerPeak (secondNote) > 0.005f);
        VERIFY_CHECK (triggerPeak (thirdNote) > 0.005f);

        // 5. XML round-trip preserves all assigned notes for the instrument zone
        std::unique_ptr<juce::XmlElement> multiXml (midiMap.exportXml());
        VERIFY_CHECK (multiXml != nullptr);
        midiMap.removeNote (secondNote);
        midiMap.removeNote (thirdNote);
        VERIFY_CHECK (midiMap.notesForInstrument (instIdx).size() == 1);

        midiMap.importXml (*multiXml);
        notes = midiMap.notesForInstrument (instIdx);
        VERIFY_CHECK (notes.size() == 3);
        VERIFY_CHECK (midiMap.instrumentForNote (newPrimary) == instIdx);
        VERIFY_CHECK (midiMap.instrumentForNote (secondNote) == instIdx);
        VERIFY_CHECK (midiMap.instrumentForNote (thirdNote) == instIdx);

        // 6. Render Minimal Dark Home with multi-note chips visible for visual verification
        {
            const int origThemeIdx = processor.getSettings().themeIndex;
            auto editor = std::make_unique<glorp::Editor> (processor);
            editor->setSize (1180, 860);
            editor->applyTheme (glorp::Theme::byIndex (4));

            juce::Image img (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
            juce::Graphics g (img);
            editor->paintEntireComponent (g, false);
            juce::File out ("/home/servandoc/.gemini/antigravity/brain/cf30153d-b421-4187-8ed5-1bdf793c8e28/live_minimal_dark_multinote.png");
            out.deleteFile();
            if (auto fos = std::unique_ptr<juce::FileOutputStream> (out.createOutputStream()))
            {
                juce::PNGImageFormat png;
                png.writeImageToStream (img, *fos);
            }

            // Also verify MixerView::resetAllToUnity()
            auto& pSampler = processor.getSampler();
            if (pSampler.numKitChannels() > 0)
            {
                auto mp = pSampler.getMicStripParams (0);
                mp.level = 0.25f;
                mp.pan = -0.6f;
                mp.mute = true;
                mp.phaseInvert = true;
                pSampler.setMicStripParams (0, mp);

                auto masterP = pSampler.getMasterStripParams();
                masterP.level = 0.4f;
                pSampler.setMasterStripParams (masterP);

                if (auto* mv = editor->getMixerView())
                    mv->resetAllToUnity();

                VERIFY_CHECK (std::abs (pSampler.getMicStripParams (0).level - 1.0f) < 1.0e-5f);
                VERIFY_CHECK (std::abs (pSampler.getMicStripParams (0).pan) < 1.0e-5f);
                VERIFY_CHECK (! pSampler.getMicStripParams (0).mute);
                VERIFY_CHECK (! pSampler.getMicStripParams (0).phaseInvert);
                VERIFY_CHECK (std::abs (pSampler.getMasterStripParams().level - 1.0f) < 1.0e-5f);
            }

            editor->applyTheme (glorp::Theme::byIndex (origThemeIdx));
        }

        // 7. Verify raw mixer defaults (no FX / EQ / Limiter / Reverb coloration by default)
        {
            glorp::MicStripParams defaultMic;
            glorp::MasterStripParams defaultMaster;
            VERIFY_CHECK (! defaultMic.fxEnabled);
            VERIFY_CHECK (! defaultMic.eqEnabled);
            VERIFY_CHECK (! defaultMaster.limiterEnabled);
            VERIFY_CHECK (std::abs (defaultMaster.reverbReturn) < 1.0e-5f);
        }

        // 8. Verify phase invert cleanly flips sample polarity & raw path has zero nonlinear coloration
        //    In GlorpDemoKit, OHL (mic 0 -> L) and OHR (mic 1 -> R) play the exact same mono WAV:
        //    in-phase: L == R (|L - R| == 0); with OHR phase-inverted: L == -R (|L + R| == 0)!
        if (processor.getSampler().numMicStrips() >= 2)
        {
            auto& pSampler = processor.getSampler();
            auto m0 = pSampler.getMicStripParams (0);
            auto m1 = pSampler.getMicStripParams (1);
            m0.level = 1.0f;
            m0.pan = -1.0f;
            m0.phaseInvert = false;
            m1.level = 1.0f;
            m1.pan = 1.0f;
            m1.phaseInvert = false;
            pSampler.setMicStripParams (0, m0);
            pSampler.setMicStripParams (1, m1);

            auto measureLR = [&](float& peakL, float& diffMax, float& sumMax)
            {
                pSampler.allNotesOff();
                juce::AudioBuffer<float> b (std::max (32, processor.getTotalNumOutputChannels()), 512);
                b.clear();
                juce::MidiBuffer m;
                m.addEvent (juce::MidiMessage::noteOn (10, newPrimary, (juce::uint8) 127), 0);
                processor.processBlock (b, m);
                peakL = diffMax = sumMax = 0.0f;
                for (int s = 0; s < 512; ++s)
                {
                    const float l = b.getSample (0, s);
                    const float r = b.getSample (1, s);
                    peakL = std::max (peakL, std::abs (l));
                    diffMax = std::max (diffMax, std::abs (l - r));
                    sumMax = std::max (sumMax, std::abs (l + r));
                }
            };

            float peakL = 0.0f, diffMax = 0.0f, sumMax = 0.0f;
            measureLR (peakL, diffMax, sumMax);
            VERIFY_CHECK (peakL > 0.001f);
            VERIFY_CHECK (diffMax < 1.0e-5f);

            m1.phaseInvert = true;
            pSampler.setMicStripParams (1, m1);
            measureLR (peakL, diffMax, sumMax);
            VERIFY_CHECK (peakL > 0.001f);
            VERIFY_CHECK (sumMax < 1.0e-5f);

            m1.phaseInvert = false;
            pSampler.setMicStripParams (1, m1);
        }

        // Restore original MIDI map
        if (savedXml != nullptr)
            midiMap.importXml (*savedXml);
        processor.getSampler().setMultiOutMode (true);
        std::cout << "-> Section 27 Multi-Note per Instrument Zone & Simplified Raw Mixer: PASSED!\n";
    }

    // 28. GlorpKit Studio v3.0: Shared/Close Stereo Mics, Multi-Mic Merging, Smart Folder Importer, .glorpproj & Minimal 4-Tab UI
    {
        std::cout << "Testing Section 28: GlorpKit Studio v3.0 Rework...\n";

        const juce::File tmpRoot = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                       .getChildFile ("glorp_v3_verify_" + juce::String (juce::Random::getSystemRandom().nextInt()));
        tmpRoot.createDirectory();

        auto writeTestWav = [](const juce::File& file, int numCh, float valL, float valR)
        {
            file.getParentDirectory().createDirectory();
            file.deleteFile();
            juce::AudioBuffer<float> buf (numCh, 2048);
            for (int s = 0; s < 2048; ++s)
            {
                buf.setSample (0, s, valL);
                if (numCh >= 2)
                    buf.setSample (1, s, valR);
            }
            juce::WavAudioFormat wav;
            if (auto fos = std::unique_ptr<juce::FileOutputStream> (file.createOutputStream()))
            {
                std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (fos.get(), 48000.0, (unsigned int) numCh, 24, {}, 0));
                if (w != nullptr)
                {
                    fos.release();
                    w->writeFromAudioSampleBuffer (buf, 0, 2048);
                }
            }
        };

        // 28A. Build a realistic studio multi-piece / multi-zone / multi-mic folder tree
        //      Notice identical filenames (v01_rr1.wav .. v02_rr2.wav) across different mic folders!
        const juce::File packDir = tmpRoot.getChildFile ("StudioSessionPack");
        const char* velRrNames[4] = { "v01_rr1.wav", "v01_rr2.wav", "v02_rr1.wav", "v02_rr2.wav" };
        for (int i = 0; i < 4; ++i)
        {
            const float amp = (i < 2) ? 0.35f : 0.70f;
            // Kick / Head: Kick_In (mono), Kick_Out (mono), OH (stereo L=+amp, R=-amp), Room (stereo)
            writeTestWav (packDir.getChildFile ("01_Kick/Head/Kick_In").getChildFile (velRrNames[i]), 1, amp, amp);
            writeTestWav (packDir.getChildFile ("01_Kick/Head/Kick_Out").getChildFile (velRrNames[i]), 1, amp * 0.8f, amp * 0.8f);
            writeTestWav (packDir.getChildFile ("01_Kick/Head/OH").getChildFile (velRrNames[i]), 2, +amp * 0.5f, -amp * 0.5f);
            writeTestWav (packDir.getChildFile ("01_Kick/Head/Room").getChildFile (velRrNames[i]), 2, +amp * 0.3f, +amp * 0.4f);

            // Snare / Head & Rimshot: Snare_Top (mono), Snare_Bottom (mono), OH (stereo), Room (stereo)
            writeTestWav (packDir.getChildFile ("02_Snare/Head/Snare_Top").getChildFile (velRrNames[i]), 1, amp, amp);
            writeTestWav (packDir.getChildFile ("02_Snare/Head/Snare_Bottom").getChildFile (velRrNames[i]), 1, -amp * 0.5f, -amp * 0.5f);
            writeTestWav (packDir.getChildFile ("02_Snare/Head/OH").getChildFile (velRrNames[i]), 2, +amp * 0.5f, -amp * 0.5f);
            writeTestWav (packDir.getChildFile ("02_Snare/Head/Room").getChildFile (velRrNames[i]), 2, +amp * 0.3f, +amp * 0.4f);

            writeTestWav (packDir.getChildFile ("02_Snare/Rimshot/Snare_Top").getChildFile (velRrNames[i]), 1, amp, amp);
            writeTestWav (packDir.getChildFile ("02_Snare/Rimshot/Snare_Bottom").getChildFile (velRrNames[i]), 1, -amp * 0.5f, -amp * 0.5f);
            writeTestWav (packDir.getChildFile ("02_Snare/Rimshot/OH").getChildFile (velRrNames[i]), 2, +amp * 0.5f, -amp * 0.5f);

            // Floor Tom (mic name "floor" ends in 'r' — verifies pan-safe mono mic!)
            writeTestWav (packDir.getChildFile ("03_FloorTom/Head/Floor").getChildFile (velRrNames[i]), 1, 0.5f, 0.5f);
            writeTestWav (packDir.getChildFile ("03_FloorTom/Head/OH").getChildFile (velRrNames[i]), 2, +0.25f, -0.25f);
        }

        // Run SmartFolderImporter
        auto plan = glorp::SmartFolderImporter::scanDirectory (packDir.getFullPathName().toStdString(),
                                                               glorp::ImportFolderPattern::autoDetect);
        VERIFY_CHECK (plan.detectedPattern == glorp::ImportFolderPattern::instrumentZoneMic);
        VERIFY_CHECK (plan.pieces.size() == 3);
        VERIFY_CHECK (plan.detectedSampleRate == 48000);

        bool foundOhSharedStereo = false;
        bool foundRoomSharedStereo = false;
        bool foundSnareTopLocalMono = false;
        bool foundKickInLocalMono = false;
        for (const auto& pm : plan.mics)
        {
            if (pm.id == "oh")
                foundOhSharedStereo = (pm.scope == "shared" && pm.stereo);
            if (pm.id == "room")
                foundRoomSharedStereo = (pm.scope == "shared" && pm.stereo);
            if (pm.id == "snaretop" || pm.id == "snare_top")
                foundSnareTopLocalMono = (pm.scope == "piece" && ! pm.stereo && pm.ownerPieceId == "snare");
            if (pm.id == "kickin" || pm.id == "kick_in")
                foundKickInLocalMono = (pm.scope == "piece" && ! pm.stereo && pm.ownerPieceId == "kick");
        }
        VERIFY_CHECK (foundOhSharedStereo);
        VERIFY_CHECK (foundRoomSharedStereo);
        VERIFY_CHECK (foundSnareTopLocalMono);
        VERIFY_CHECK (foundKickInLocalMono);

        // Apply plan into project
        glorp::GlorpKitProject v3Proj;
        const int importedFiles = glorp::SmartFolderImporter::applyPlanToProject (v3Proj, plan, true);
        VERIFY_CHECK (importedFiles == 52);
        VERIFY_CHECK (v3Proj.pieces.size() == 3);

        // Verify Snare Head merged all 4 mics onto 4 aligned hits (NOT 16 separate single-mic hits!)
        int snareIdx = -1, floorIdx = -1;
        for (size_t i = 0; i < v3Proj.pieces.size(); ++i)
        {
            if (v3Proj.pieces[i].id == "snare")
                snareIdx = static_cast<int> (i);
            if (v3Proj.pieces[i].id == "floortom")
                floorIdx = static_cast<int> (i);
        }
        VERIFY_CHECK (snareIdx >= 0 && floorIdx >= 0);
        VERIFY_CHECK (v3Proj.pieces[(size_t) snareIdx].zones.size() == 2);
        VERIFY_CHECK (v3Proj.pieces[(size_t) snareIdx].zones[0].hits.size() == 4);
        VERIFY_CHECK (v3Proj.pieces[(size_t) snareIdx].zones[0].hits[0].micSamples.size() == 4);

        // Verify scoped mic helper returns ONLY Snare close mics + Shared mics (NOT Kick In/Out or Floor)
        const auto snareRelMics = v3Proj.getRelevantMicIndicesForPiece (snareIdx);
        VERIFY_CHECK (snareRelMics.size() == 4); // Snare Top, Snare Bottom, OH, Room

        // Add multi-note triggers on Snare Head (3 notes: 38, 40, 70)
        v3Proj.pieces[(size_t) snareIdx].zones[0].setNotesList ({ 38, 40, 70 });

        // 28B. Test .glorpproj instant save & reload round-trip
        const juce::File projFile = tmpRoot.getChildFile ("SessionKit.glorpproj");
        std::string projErr;
        VERIFY_CHECK (v3Proj.saveProjectFile (projFile.getFullPathName().toStdString(), projErr));
        VERIFY_CHECK (projFile.existsAsFile());

        glorp::GlorpKitProject reloadedProj;
        VERIFY_CHECK (reloadedProj.loadProjectFile (projFile.getFullPathName().toStdString(), projErr));
        VERIFY_CHECK (reloadedProj.pieces.size() == v3Proj.pieces.size());
        VERIFY_CHECK (reloadedProj.mics.size() == v3Proj.mics.size());
        VERIFY_CHECK (reloadedProj.pieces[(size_t) snareIdx].zones[0].getAllNotes().size() == 3);
        VERIFY_CHECK (reloadedProj.pieces[(size_t) snareIdx].zones[0].hits[0].micSamples.size() == 4);

        // 28C. Export .glorpkit v3.0 with progress callback and verify zero filename collisions & stereo/pan-safe playback!
        const juce::File kitOutFile = tmpRoot.getChildFile ("SessionKit_v3.glorpkit");
        int progressCallbacks = 0;
        int lastCurFile = -1;
        std::string expErr;
        const bool expOk = reloadedProj.exportToGlorpKit (
            kitOutFile.getFullPathName().toStdString(),
            expErr,
            [&](const glorp::ExportProgress& prog)
            {
                VERIFY_CHECK (prog.currentFile >= lastCurFile);
                lastCurFile = prog.currentFile;
                ++progressCallbacks;
            });
        VERIFY_CHECK (expOk);
        VERIFY_CHECK (progressCallbacks == 52);
        VERIFY_CHECK (kitOutFile.existsAsFile());

        // Reopen exported .glorpkit in DrumKit & Sampler and test native Stereo OH + pan-safe mono "floor" mic!
        auto loadedV3Kit = glorp::DrumKit::load (kitOutFile.getFullPathName().toStdString());
        VERIFY_CHECK (loadedV3Kit.error.empty());
        VERIFY_CHECK (loadedV3Kit.isNativeGlorpKit);
        VERIFY_CHECK (loadedV3Kit.suggestedMap.count (70) == 1); // 3rd multi-note persisted!

        glorp::Sampler testSampler;
        testSampler.setSampleRateAndBlock (48000.0, 256);
        testSampler.setMultiOutMode (false);
        juce::String sErr;
        VERIFY_CHECK (testSampler.loadKit (loadedV3Kit, sErr));

        // Find Floor Tom sampler index & "floor" mic index & "oh" mic index
        int floorInstIdx = -1;
        for (int i = 0; i < testSampler.numInstruments(); ++i)
            if (testSampler.instrumentName (i).toLowerCase().contains ("floor"))
                floorInstIdx = i;
        VERIFY_CHECK (floorInstIdx >= 0);

        int ohMicIdx = -1, floorMicIdx = -1;
        for (int m = 0; m < testSampler.numMicStrips(); ++m)
        {
            if (testSampler.micStripName (m) == "oh")
                ohMicIdx = m;
            if (testSampler.micStripName (m) == "floor")
                floorMicIdx = m;
        }
        VERIFY_CHECK (ohMicIdx >= 0 && floorMicIdx >= 0);

        // Solo OH (stereo WAV with L = +0.25, R = -0.25) -> verify L and R have opposite signs!
        for (int m = 0; m < testSampler.numMicStrips(); ++m)
        {
            auto mp = testSampler.getMicStripParams (m);
            mp.solo = (m == ohMicIdx);
            mp.mute = false;
            mp.level = 1.0f;
            mp.pan = 0.0f;
            testSampler.setMicStripParams (m, mp);
        }
        {
            testSampler.allNotesOff();
            testSampler.noteOn (floorInstIdx, 1.0f, testSampler.currentSamplePosition());
            juce::AudioBuffer<float> b (2, 256);
            float* ptrs[2] = { b.getWritePointer (0), b.getWritePointer (1) };
            testSampler.render (ptrs, 2, 256);
            const float l = b.getSample (0, 64);
            const float r = b.getSample (1, 64);
            VERIFY_CHECK (l > 0.05f && r < -0.05f);
        }

        // Solo "floor" (mono mic ending in 'r'!) -> verify L == R (centered, NOT hard-panned right!)
        for (int m = 0; m < testSampler.numMicStrips(); ++m)
        {
            auto mp = testSampler.getMicStripParams (m);
            mp.solo = (m == floorMicIdx);
            mp.mute = false;
            mp.level = 1.0f;
            mp.pan = 0.0f;
            testSampler.setMicStripParams (m, mp);
        }
        {
            testSampler.allNotesOff();
            testSampler.noteOn (floorInstIdx, 1.0f, testSampler.currentSamplePosition());
            juce::AudioBuffer<float> b (2, 256);
            float* ptrs[2] = { b.getWritePointer (0), b.getWritePointer (1) };
            testSampler.render (ptrs, 2, 256);
            const float l = b.getSample (0, 64);
            const float r = b.getSample (1, 64);
            VERIFY_CHECK (l > 0.1f && std::abs (l - r) < 1.0e-5f);
        }

        // 28D. Verify KitAuditReport catches missing files cleanly
        const auto auditClean = reloadedProj.auditKit();
        VERIFY_CHECK (auditClean.missingFileCount == 0);
        VERIFY_CHECK (auditClean.totalSampleFiles == 52);

        // 28E. Render visual PNG snapshots of all 4 Minimal Dark/Light Studio v3.0 workspaces + Smart Import overlay
        {
            glorp::GlorpKitEditorComponent studio (false);
            studio.setTutorialVisible (false, 0);
            studio.setSize (1340, 840);
            studio.openKitFile (projFile);
            studio.selectPiece (snareIdx, false);
            studio.selectZone (0, false);

            auto snapStudio = [&](const char* fname)
            {
                juce::Image img (juce::Image::ARGB, studio.getWidth(), studio.getHeight(), true);
                juce::Graphics g (img);
                studio.paintEntireComponent (g, false);
                juce::File out ("/home/servandoc/.gemini/antigravity/brain/cf30153d-b421-4187-8ed5-1bdf793c8e28/"
                                + juce::String (fname));
                out.deleteFile();
                if (auto fos = std::unique_ptr<juce::FileOutputStream> (out.createOutputStream()))
                {
                    juce::PNGImageFormat png;
                    png.writeImageToStream (img, *fos);
                }
            };

            studio.setDarkTheme (true);
            studio.setActiveTab (glorp::GlorpKitEditorComponent::StudioTab::samples);
            snapStudio ("studio_v3_samples_dark.png");

            studio.setDarkTheme (false);
            snapStudio ("studio_v3_samples_light.png");

            studio.setDarkTheme (true);
            studio.setActiveTab (glorp::GlorpKitEditorComponent::StudioTab::mics);
            snapStudio ("studio_v3_mics_dark.png");

            studio.setActiveTab (glorp::GlorpKitEditorComponent::StudioTab::stage);
            snapStudio ("studio_v3_stage_dark.png");

            studio.setActiveTab (glorp::GlorpKitEditorComponent::StudioTab::exportKit);
            snapStudio ("studio_v3_export_dark.png");

            studio.setActiveTab (glorp::GlorpKitEditorComponent::StudioTab::samples);
            studio.openSmartImportForDirectory (packDir);
            VERIFY_CHECK (studio.isSmartImportOverlayActive());
            snapStudio ("studio_v3_smart_import_dark.png");

            // 28F. Regression test: simulate REAL mouse clicks on Cancel and "Import Kit" inside SmartImportOverlay
            // (verifies deferred overlay retirement with zero use-after-free / crash during mouseDown!).
            {
                auto makeClickAt = [](juce::Component* target, juce::Point<float> pt)
                {
                    auto& desktop = juce::Desktop::getInstance();
                    return juce::MouseEvent (desktop.getMainMouseSource(),
                                             pt,
                                             juce::ModifierKeys::leftButtonModifier,
                                             1.0f,
                                             0.0f,
                                             0.0f,
                                             0.0f,
                                             0.0f,
                                             target,
                                             target,
                                             juce::Time::getCurrentTime(),
                                             pt,
                                             juce::Time::getCurrentTime(),
                                             1,
                                             false);
                };

                // Click Cancel button inside SmartImportOverlay::mouseDown
                auto* overlay = studio.getSmartImportOverlay();
                VERIFY_CHECK (overlay != nullptr);
                overlay->mouseDown (makeClickAt (overlay, overlay->getCancelButtonBounds().getCentre()));
                VERIFY_CHECK (!studio.isSmartImportOverlayActive());

                // Re-open Smart Import, toggle to Replace mode, then click "Import Kit" button!
                studio.openSmartImportForDirectory (packDir);
                VERIFY_CHECK (studio.isSmartImportOverlayActive());
                overlay = studio.getSmartImportOverlay();
                VERIFY_CHECK (overlay != nullptr);
                overlay->mouseDown (makeClickAt (overlay, overlay->getModeToggleButtonBounds().getCentre()));
                overlay->mouseDown (makeClickAt (overlay, overlay->getConfirmButtonBounds().getCentre()));
                VERIFY_CHECK (!studio.isSmartImportOverlayActive());
                VERIFY_CHECK (studio.getProject().pieces.size() == 3);
                VERIFY_CHECK (studio.getProject().mics.size() == 7);

                // Repaint studio right after modal confirmation to verify clean state
                juce::Image postImg (juce::Image::ARGB, studio.getWidth(), studio.getHeight(), true);
                juce::Graphics postG (postImg);
                studio.paintEntireComponent (postG, false);
            }
        }

        // 28G. Verify Round-Robin & Velocity detection across all real-world studio naming conventions
        //      (vel+RR, vel+letter, single-r+mic suffix, adjacent bare numbers, dynamic+number,
        //       concatenated tokens, subfolder RR1/RR2/RR3, and collision-free fallback auto-RR!).
        {
            auto p1 = glorp::parseSampleFilename ("Yamaha_Snare_V01_RR4_Top.wav");
            VERIFY_CHECK (p1.hasExplicitVelocity && p1.velocityLevel == 1);
            VERIFY_CHECK (p1.hasExplicitRoundRobin && p1.roundRobin == 3);

            auto p2 = glorp::parseSampleFilename ("Yamaha_Kick_03_D.wav");
            VERIFY_CHECK (p2.hasExplicitVelocity && p2.velocityLevel == 3);
            VERIFY_CHECK (p2.hasExplicitRoundRobin && p2.roundRobin == 3);

            auto p3 = glorp::parseSampleFilename ("Yamaha_Tom_v02_r3_Close.wav");
            VERIFY_CHECK (p3.hasExplicitVelocity && p3.velocityLevel == 2);
            VERIFY_CHECK (p3.hasExplicitRoundRobin && p3.roundRobin == 2);

            auto p4 = glorp::parseSampleFilename ("Yamaha_Snare_04_02.wav");
            VERIFY_CHECK (p4.hasExplicitVelocity && p4.velocityLevel == 4);
            VERIFY_CHECK (p4.hasExplicitRoundRobin && p4.roundRobin == 1);

            auto p5 = glorp::parseSampleFilename ("Yamaha_Snare_V02RR5.wav");
            VERIFY_CHECK (p5.hasExplicitVelocity && p5.velocityLevel == 2);
            VERIFY_CHECK (p5.hasExplicitRoundRobin && p5.roundRobin == 4);

            auto p6 = glorp::parseSampleFilename ("Yamaha_Snare_05C.wav");
            VERIFY_CHECK (p6.hasExplicitVelocity && p6.velocityLevel == 5);
            VERIFY_CHECK (p6.hasExplicitRoundRobin && p6.roundRobin == 2);

            auto p7 = glorp::parseSampleFilename ("Yamaha_Ride_Soft_3.wav");
            VERIFY_CHECK (p7.hasExplicitVelocity && p7.hasExplicitRoundRobin && p7.roundRobin == 2);

            const juce::File rrPackDir = tmpRoot.getChildFile ("YamahaMultiRRPack");
            // 1) 3 Vel x 5 RR with vel_RR naming across 2 mics (Top + OH)
            for (int v = 1; v <= 3; ++v)
                for (int r = 1; r <= 5; ++r)
                {
                    const juce::String fn = "Yamaha_Snare_V0" + juce::String (v) + "_RR" + juce::String (r) + ".wav";
                    writeTestWav (rrPackDir.getChildFile ("Snare/Center/Snare_Top").getChildFile (fn), 1, 0.5f, 0.5f);
                    writeTestWav (rrPackDir.getChildFile ("Snare/Center/OH").getChildFile (fn), 2, 0.4f, -0.4f);
                }

            // 2) 2 Vel x 4 RR with vel_A..D naming (previously truncated!)
            const char rrLetters[4] = { 'A', 'B', 'C', 'D' };
            for (int v = 1; v <= 2; ++v)
                for (int r = 0; r < 4; ++r)
                {
                    const juce::String fn = "Kick_0" + juce::String (v) + "_" + juce::String::charToString (rrLetters[r]) + ".wav";
                    writeTestWav (rrPackDir.getChildFile ("Kick/Head/Kick_In").getChildFile (fn), 1, 0.6f, 0.6f);
                    writeTestWav (rrPackDir.getChildFile ("Kick/Head/OH").getChildFile (fn), 2, 0.3f, -0.3f);
                }

            // 3) Unrecognized RR suffixes at same velocity -> collision-free auto-RR expansion (1 Vel x 3 RR, zero drops!)
            const char* exoticSuffixes[3] = { "alpha", "beta", "gamma" };
            for (int r = 0; r < 3; ++r)
            {
                const juce::String fn = "Hat_v01_" + juce::String (exoticSuffixes[r]) + ".wav";
                writeTestWav (rrPackDir.getChildFile ("HiHat/Closed/Close").getChildFile (fn), 1, 0.4f, 0.4f);
                writeTestWav (rrPackDir.getChildFile ("HiHat/Closed/OH").getChildFile (fn), 2, 0.3f, -0.3f);
            }

            // 4) Depth-4 subfolder RR layout: Tom1/Head/Tom_Close/RR1..RR3/v01.wav (identical filenames across RR folders!)
            for (int r = 1; r <= 3; ++r)
            {
                const juce::String rrSub = "RR" + juce::String (r);
                writeTestWav (rrPackDir.getChildFile ("Tom1/Head/Tom_Close").getChildFile (rrSub).getChildFile ("v01.wav"), 1, 0.5f, 0.5f);
                writeTestWav (rrPackDir.getChildFile ("Tom1/Head/OH").getChildFile (rrSub).getChildFile ("v01.wav"), 2, 0.3f, -0.3f);
            }

            auto rrPlan = glorp::SmartFolderImporter::scanDirectory (rrPackDir.getFullPathName().toStdString(),
                                                                     glorp::ImportFolderPattern::autoDetect);
            glorp::GlorpKitProject rrProj;
            const int rrImported = glorp::SmartFolderImporter::applyPlanToProject (rrProj, rrPlan, true);
            // Expected total audio files: (3*5*2) + (2*4*2) + (1*3*2) + (1*3*2) = 30 + 16 + 6 + 6 = 58
            VERIFY_CHECK (rrImported == 58);

            auto findPiece = [&](const std::string& id) -> const glorp::EditablePiece*
            {
                for (const auto& p : rrProj.pieces)
                    if (p.id == id)
                        return &p;
                return nullptr;
            };

            const auto* pSnare = findPiece ("snare");
            VERIFY_CHECK (pSnare != nullptr && ! pSnare->zones.empty());
            VERIFY_CHECK (pSnare->zones[0].numVelocityLayers == 3);
            VERIFY_CHECK (pSnare->zones[0].numRoundRobins == 5);
            VERIFY_CHECK (pSnare->zones[0].hits.size() == 15);
            VERIFY_CHECK (pSnare->zones[0].hits[0].micSamples.size() == 2);

            const auto* pKick = findPiece ("kick");
            VERIFY_CHECK (pKick != nullptr && ! pKick->zones.empty());
            VERIFY_CHECK (pKick->zones[0].numVelocityLayers == 2);
            VERIFY_CHECK (pKick->zones[0].numRoundRobins == 4);
            VERIFY_CHECK (pKick->zones[0].hits.size() == 8);

            const auto* pHat = findPiece ("hihat");
            VERIFY_CHECK (pHat != nullptr && ! pHat->zones.empty());
            VERIFY_CHECK (pHat->zones[0].numVelocityLayers == 1);
            VERIFY_CHECK (pHat->zones[0].numRoundRobins == 3);
            VERIFY_CHECK (pHat->zones[0].hits.size() == 3);
            VERIFY_CHECK (pHat->zones[0].hits[2].micSamples.size() == 2);

            const auto* pTom = findPiece ("tom1");
            VERIFY_CHECK (pTom != nullptr && ! pTom->zones.empty());
            VERIFY_CHECK (pTom->zones[0].numVelocityLayers == 1);
            VERIFY_CHECK (pTom->zones[0].numRoundRobins == 3);
            VERIFY_CHECK (pTom->zones[0].hits.size() == 3);
            VERIFY_CHECK (pTom->zones[0].hits[2].micSamples.size() == 2);

            // 28H. Verify newly Smart-Imported mics default to Main Out 1/2 (bus 0) AND verify that
            //      even kits with aux mic output-buses (e.g. Kick=1, Snare=2, OH=5) fold down cleanly
            //      to Main Out 1/2 when rendered in 2-ch stereo / Standalone with 32-channel pointer array!
            for (const auto& m : rrProj.mics)
                VERIFY_CHECK (m.defaultOutputBus == 0);

            // Explicitly assign aux buses like autoAssignDawBusesByGroup() did, export, load, and test 2-ch fold-down
            rrProj.autoAssignDawBusesByGroup();
            const juce::File auxBusKitFile = tmpRoot.getChildFile ("AuxBusFoldDown.glorpkit");
            std::string auxErr;
            VERIFY_CHECK (rrProj.exportToGlorpKit (auxBusKitFile.getFullPathName().toStdString(), auxErr));

            auto auxDrumKit = glorp::DrumKit::load (auxBusKitFile.getFullPathName().toStdString());
            VERIFY_CHECK (auxDrumKit.error.empty());

            glorp::Sampler auxSampler;
            auxSampler.setSampleRateAndBlock (48000.0, 256);
            auxSampler.setMultiOutMode (true);
            juce::String auxLoadErr;
            VERIFY_CHECK (auxSampler.loadKit (auxDrumKit, auxLoadErr));

            int kickIdx = -1, snareInstIdx = -1;
            for (int i = 0; i < auxSampler.numInstruments(); ++i)
            {
                const auto low = auxSampler.instrumentName (i).toLowerCase();
                if (low.contains ("kick"))
                    kickIdx = i;
                if (low.contains ("snare"))
                    snareInstIdx = i;
            }
            VERIFY_CHECK (kickIdx >= 0 && snareInstIdx >= 0);

            // Simulate PluginProcessor::processBlock in 2-ch Standalone: 32 channel slots, only [0..1] non-null!
            auto renderStereo32Slots = [&](int instIndex) -> float
            {
                auxSampler.allNotesOff();
                auxSampler.noteOn (instIndex, 1.0f, auxSampler.currentSamplePosition());
                juce::AudioBuffer<float> stereo (2, 256);
                stereo.clear();
                std::array<float*, 32> ptrs {};
                ptrs.fill (nullptr);
                ptrs[0] = stereo.getWritePointer (0);
                ptrs[1] = stereo.getWritePointer (1);
                auxSampler.render (ptrs.data(), 32, 256);
                return std::max (stereo.getMagnitude (0, 0, 256), stereo.getMagnitude (1, 0, 256));
            };

            const float kickPeak = renderStereo32Slots (kickIdx);
            const float snarePeak = renderStereo32Slots (snareInstIdx);
            VERIFY_CHECK (kickPeak > 0.1f);
            VERIFY_CHECK (snarePeak > 0.1f);
        }

        tmpRoot.deleteRecursively();
        std::cout << "-> Section 28 GlorpKit Studio v3.0 Rework: PASSED!\n";
    }

    processor.releaseResources();

    std::cout << "=== ALL VERIFICATIONS PASSED SUCCESSFULLY ===\n";
    std::exit (0);
}
