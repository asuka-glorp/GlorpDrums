/*
    SmartFolderImporter.h - Recursive multi-mic studio drum sample folder scanner & classifier.
    Auto-detects Instrument / Zone / Mic (Shared vs Piece-Local, Stereo vs Mono) / Velocity / Round-Robin
    from folder structures and filenames, producing an editable ImportPlan preview before committing.
*/

#pragma once

#include "GlorpKitProject.h"

#include <cstdint>
#include <string>
#include <vector>

namespace glorp
{

enum class ImportFolderPattern
{
    autoDetect = 0,
    instrumentZoneMic, // <Piece>/<Zone>/<Mic>/*.wav
    instrumentMic,     // <Piece>/<Mic>/*.wav (zone from filename)
    micInstrumentZone, // <Mic>/<Piece>/<Zone>/*.wav or <Mic>/<Piece>/*.wav
    filenameTokens     // Flat or mixed folder: parse piece/zone/mic/vel/rr from filename
};

struct ScannedAudioFile
{
    std::string fullPath;
    std::string relPath;
    std::vector<std::string> dirSegments; // Relative directory parts above filename
    std::string fileName;
    WavHeaderInfo wavInfo;
};

struct PlannedMic
{
    std::string id;
    std::string title;
    std::string scope = "shared"; // "shared" | "piece"
    std::string ownerPieceId;
    bool stereo = false;
    bool included = true;
    int fileCount = 0;
    std::vector<std::string> seenOnPieces;
};

struct PlannedZone
{
    std::string name;
    int defaultMidiNote = 36;
    int numVelocityLayers = 1;
    int numRoundRobins = 1;
    bool included = true;
    std::vector<EditableHit> hits;
    std::vector<std::string> micIdsPresent;
};

struct PlannedPiece
{
    std::string id;
    std::string name;
    std::string graphicId = "snare";
    bool included = true;
    std::vector<PlannedZone> zones;
};

struct ImportPlan
{
    std::string rootDirectory;
    ImportFolderPattern requestedPattern = ImportFolderPattern::autoDetect;
    ImportFolderPattern detectedPattern = ImportFolderPattern::instrumentZoneMic;
    int detectedSampleRate = 48000;
    int totalAudioFiles = 0;
    int64_t totalBytes = 0;

    std::vector<ScannedAudioFile> rawFiles;
    std::vector<PlannedMic> mics;
    std::vector<PlannedPiece> pieces;
};

class SmartFolderImporter
{
  public:
    /// Recursively scans `rootDir` for .wav/.flac/.ogg files, probes WAV headers, and builds an ImportPlan.
    static ImportPlan scanDirectory(const std::string &rootDir,
                                    ImportFolderPattern pattern = ImportFolderPattern::autoDetect);

    /// Re-runs classification on already-scanned `plan.rawFiles` using a different folder pattern (instant, no disk
    /// I/O).
    static void reparsePlan(ImportPlan &plan, ImportFolderPattern pattern);

    /// Commits an edited ImportPlan into `project` (either replacing existing pieces/mics or merging into them).
    /// Returns total number of sample files imported.
    static int applyPlanToProject(GlorpKitProject &project, const ImportPlan &plan, bool replaceExisting = false);

    static const char *patternDisplayName(ImportFolderPattern p) noexcept;
};

} // namespace glorp
