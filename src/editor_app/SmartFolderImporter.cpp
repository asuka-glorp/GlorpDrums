/*
    SmartFolderImporter.cpp - Recursive multi-mic studio drum sample folder scanner & classifier.
*/

#include "SmartFolderImporter.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <map>
#include <set>

namespace fs = std::filesystem;

namespace glorp
{

namespace
{

std::string toLowerCopy(std::string s)
{
    for (char &c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trimCopy(std::string s)
{
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
        s.erase(s.begin());
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
        s.pop_back();
    return s;
}

/// Strips leading sort numbers like "01_Kick", "02 - Snare", "1. HiHat" and prettifies separators.
std::string cleanLabel(const std::string &raw)
{
    std::string s = trimCopy(raw);
    size_t i = 0;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i])))
        ++i;
    if (i > 0 && i < s.size() && (s[i] == '_' || s[i] == '-' || s[i] == '.' || s[i] == ' '))
    {
        while (i < s.size() && (s[i] == '_' || s[i] == '-' || s[i] == '.' || s[i] == ' '))
            ++i;
        if (i < s.size())
            s = s.substr(i);
    }
    for (char &c : s)
        if (c == '_')
            c = ' ';
    return trimCopy(s);
}

bool isAudioExtension(const fs::path &p)
{
    const auto ext = toLowerCopy(p.extension().string());
    return ext == ".wav" || ext == ".flac" || ext == ".ogg" || ext == ".aif" || ext == ".aiff";
}

bool looksLikeSharedMicName(const std::string &raw)
{
    const auto low = toLowerCopy(raw);
    static const char *kSharedKeywords[] = {
        "overhead", "oh",  "room", "amb", "hall",  "chamber", "far",   "crush", "trash",  "comp",   "mono",     "bleed",
        "kit",      "mix", "bus",  "pzm", "wurst", "crotch",  "front", "rear",  "stereo", "ribbon", "condenser"};
    for (const char *kw : kSharedKeywords)
    {
        if (low == kw)
            return true;
        if (std::strlen(kw) >= 3 && low.find(kw) != std::string::npos)
            return true;
    }
    // Check token-delimited "oh" (e.g. "oh_l", "oh_r", "oh stereo", "oh-left")
    if (low.rfind("oh_", 0) == 0 || low.rfind("oh-", 0) == 0 || low.rfind("oh ", 0) == 0
        || low.find("_oh") != std::string::npos || low.find("-oh") != std::string::npos
        || low.find(" oh") != std::string::npos)
        return true;
    return false;
}

bool looksLikeAnyMicName(const std::string &raw)
{
    if (looksLikeSharedMicName(raw))
        return true;
    const auto low = toLowerCopy(raw);
    static const char *kCloseMicKeywords[] = {
        "top",   "bottom", "btm",  "bot", "under",  "in",    "out",      "inside", "outside", "sub",
        "close", "direct", "spot", "mic", "batter", "reso",  "resonant", "beater", "shell",   "sm57",
        "d112",  "beta52", "u47",  "u87", "c414",   "md421", "e604",     "km184",  "royer"};
    for (const char *kw : kCloseMicKeywords)
    {
        if (low == kw)
            return true;
        if (std::strlen(kw) >= 3 && low.find(kw) != std::string::npos)
            return true;
    }
    // Check suffix/token "_in", "_out", "_top", "_bot", "_l", "_r"
    auto hasToken = [&](const std::string &tok)
    {
        return low == tok || low.find("_" + tok) != std::string::npos || low.find("-" + tok) != std::string::npos
               || low.find(" " + tok) != std::string::npos;
    };
    return hasToken("in") || hasToken("out") || hasToken("top") || hasToken("bot") || hasToken("btm") || hasToken("sub")
           || hasToken("oh");
}

bool looksLikePieceName(const std::string &raw)
{
    const auto low = toLowerCopy(raw);
    static const char *kPieces[] = {"kick",    "bd",   "bass",  "snare", "sd",    "snr",  "hat",    "hihat",  "hh",
                                    "tom",     "ftom", "floor", "rack",  "crash", "ride", "china",  "splash", "cymbal",
                                    "cowbell", "bell", "stack", "tamb",  "clap",  "perc", "timbale"};
    for (const char *kw : kPieces)
        if (low.find(kw) != std::string::npos)
            return true;
    return false;
}

bool looksLikeZoneName(const std::string &raw)
{
    const auto low = toLowerCopy(raw);
    static const char *kZones[] = {
        "head", "center", "centre", "ctr",    "rim",   "rimshot", "sidestick", "cross", "xstick", "edge",  "bow",
        "bell", "cup",    "choke",  "closed", "open",  "semi",    "half",      "pedal", "foot",   "chick", "splash",
        "flam", "buzz",   "roll",   "ghost",  "tight", "loose",   "tip",       "shank", "hit",    "main",  "offcenter"};
    for (const char *kw : kZones)
        if (low.find(kw) != std::string::npos)
            return true;
    return false;
}

int defaultMidiNoteForPieceZone(const std::string &pieceId, const std::string &zoneName, int fallbackNote)
{
    const auto p = toLowerCopy(pieceId);
    const auto z = toLowerCopy(zoneName);
    if (p.find("kick") != std::string::npos || p == "bd")
        return 36;
    if (p.find("snare") != std::string::npos || p == "sd")
    {
        if (z.find("side") != std::string::npos || z.find("cross") != std::string::npos
            || z.find("click") != std::string::npos)
            return 37;
        if (z.find("rim") != std::string::npos)
            return 40;
        return 38;
    }
    if (p.find("hat") != std::string::npos || p == "hh")
    {
        if (z.find("pedal") != std::string::npos || z.find("foot") != std::string::npos
            || z.find("chick") != std::string::npos)
            return 44;
        if (z.find("open") != std::string::npos)
            return 46;
        if (z.find("splash") != std::string::npos)
            return 63;
        return 42;
    }
    if (p.find("floor") != std::string::npos || p.find("ftom") != std::string::npos)
        return (p.find("2") != std::string::npos) ? 41 : 43;
    if (p.find("tom3") != std::string::npos)
        return 45;
    if (p.find("tom2") != std::string::npos)
        return 47;
    if (p.find("tom") != std::string::npos)
        return 48;
    if (p.find("ride") != std::string::npos)
    {
        if (z.find("bell") != std::string::npos)
            return 53;
        if (z.find("edge") != std::string::npos || z.find("crash") != std::string::npos)
            return 59;
        return 51;
    }
    if (p.find("china") != std::string::npos)
        return 52;
    if (p.find("splash") != std::string::npos)
        return 55;
    if (p.find("crash2") != std::string::npos)
        return 57;
    if (p.find("crash") != std::string::npos)
        return 49;
    if (p.find("cowbell") != std::string::npos)
        return 56;
    return std::clamp(fallbackNote, 24, 108);
}

std::string guessGraphicForPiece(const std::string &pieceName)
{
    if (const auto *def = findDefaultPieceLayout(pieceName))
        return def->graphic;
    const auto low = toLowerCopy(pieceName);
    if (low.find("kick") != std::string::npos)
        return "kick";
    if (low.find("snare") != std::string::npos)
        return "snare";
    if (low.find("hat") != std::string::npos)
        return "hihat";
    if (low.find("floor") != std::string::npos || low.find("ftom") != std::string::npos)
        return "f_tom";
    if (low.find("tom2") != std::string::npos || low.find("mid") != std::string::npos)
        return "tom_2";
    if (low.find("tom") != std::string::npos)
        return "tom_1";
    if (low.find("ride") != std::string::npos)
        return "ride";
    if (low.find("crash2") != std::string::npos || low.find("china") != std::string::npos)
        return "crash_2";
    if (low.find("crash") != std::string::npos || low.find("splash") != std::string::npos)
        return "crash_1";
    return "snare";
}

/// Extract a mic token from a filename stem when using flat/filename mode.
std::string extractMicTokenFromStem(const std::string &stem)
{
    std::string norm = stem;
    for (char &c : norm)
        if (c == '-' || c == '.')
            c = '_';

    std::vector<std::string> tokens;
    size_t start = 0;
    while (start < norm.size())
    {
        auto sep = norm.find_first_of("_ ", start);
        if (sep == std::string::npos)
            sep = norm.size();
        if (sep > start)
            tokens.push_back(norm.substr(start, sep - start));
        start = sep + 1;
    }

    for (size_t i = 0; i < tokens.size(); ++i)
    {
        const auto low = toLowerCopy(tokens[i]);
        if (looksLikeAnyMicName(low))
        {
            // Pair adjacent L/R or Top/Bottom or Close/Far qualifiers if present
            if (i + 1 < tokens.size())
            {
                const auto nextLow = toLowerCopy(tokens[i + 1]);
                if (nextLow == "l" || nextLow == "r" || nextLow == "left" || nextLow == "right" || nextLow == "close"
                    || nextLow == "far" || nextLow == "stereo" || nextLow == "mono" || nextLow == "top"
                    || nextLow == "bottom" || nextLow == "btm" || nextLow == "in" || nextLow == "out")
                {
                    return tokens[i] + " " + tokens[i + 1];
                }
            }
            return tokens[i];
        }
    }
    return "Close";
}

/// Natural numeric comparison (so "v2" < "v10" and "rr2" < "rr10", case-insensitive).
bool naturalLess(const std::string &a, const std::string &b)
{
    size_t ia = 0, ib = 0;
    while (ia < a.size() && ib < b.size())
    {
        const bool da = std::isdigit(static_cast<unsigned char>(a[ia])) != 0;
        const bool db = std::isdigit(static_cast<unsigned char>(b[ib])) != 0;
        if (da && db)
        {
            size_t ea = ia, eb = ib;
            while (ea < a.size() && std::isdigit(static_cast<unsigned char>(a[ea])))
                ++ea;
            while (eb < b.size() && std::isdigit(static_cast<unsigned char>(b[eb])))
                ++eb;
            size_t za = ia, zb = ib;
            while (za < ea && a[za] == '0')
                ++za;
            while (zb < eb && b[zb] == '0')
                ++zb;
            const size_t la = ea - za;
            const size_t lb = eb - zb;
            if (la != lb)
                return la < lb;
            for (size_t k = 0; k < la; ++k)
                if (a[za + k] != b[zb + k])
                    return a[za + k] < b[zb + k];
            if ((ea - ia) != (eb - ib))
                return (ea - ia) < (eb - ib);
            ia = ea;
            ib = eb;
        }
        else
        {
            const int ca = std::tolower(static_cast<unsigned char>(a[ia]));
            const int cb = std::tolower(static_cast<unsigned char>(b[ib]));
            if (ca != cb)
                return ca < cb;
            ++ia;
            ++ib;
        }
    }
    return ia == a.size() && ib < b.size();
}

/// Extended velocity / round-robin parsing (delegates to token-aware parseSampleFilename).
void parseVelAndRr(const std::string &filePath,
                   int &outVel1Based,
                   int &outRr0Based,
                   bool &hasVel,
                   bool &hasRr,
                   std::string &outZone,
                   bool &hasZone,
                   std::string &outInst)
{
    auto info = parseSampleFilename(filePath);
    outVel1Based = info.velocityLevel;
    outRr0Based = info.roundRobin;
    hasVel = info.hasExplicitVelocity;
    hasRr = info.hasExplicitRoundRobin;
    outZone = info.zone;
    hasZone = info.hasExplicitZone;
    outInst = info.instrument;
}

ImportFolderPattern detectBestPattern(const std::vector<ScannedAudioFile> &files)
{
    if (files.empty())
        return ImportFolderPattern::filenameTokens;

    int depth1 = 0, depth2 = 0, depth3Plus = 0;
    int seg0PieceScore = 0, seg0MicScore = 0;
    int seg1ZoneScore = 0, seg1MicScore = 0, seg1PieceScore = 0;
    int seg2MicScore = 0, seg2ZoneScore = 0;

    for (const auto &f : files)
    {
        const size_t d = f.dirSegments.size();
        if (d == 1)
            ++depth1;
        else if (d == 2)
            ++depth2;
        else if (d >= 3)
            ++depth3Plus;

        if (d >= 1)
        {
            if (looksLikePieceName(f.dirSegments[0]))
                ++seg0PieceScore;
            if (looksLikeSharedMicName(f.dirSegments[0])
                || (looksLikeAnyMicName(f.dirSegments[0]) && !looksLikePieceName(f.dirSegments[0])))
                ++seg0MicScore;
        }
        if (d >= 2)
        {
            if (looksLikeZoneName(f.dirSegments[1]))
                ++seg1ZoneScore;
            if (looksLikeAnyMicName(f.dirSegments[1]))
                ++seg1MicScore;
            if (looksLikePieceName(f.dirSegments[1]))
                ++seg1PieceScore;
        }
        if (d >= 3)
        {
            if (looksLikeAnyMicName(f.dirSegments[2]))
                ++seg2MicScore;
            if (looksLikeZoneName(f.dirSegments[2]))
                ++seg2ZoneScore;
        }
    }

    if (depth3Plus >= depth2 && depth3Plus > 0)
    {
        if (seg0MicScore > seg0PieceScore && seg1PieceScore > 0)
            return ImportFolderPattern::micInstrumentZone;
        if (seg2ZoneScore > seg2MicScore && seg1MicScore > seg1ZoneScore)
            return ImportFolderPattern::instrumentMic;
        return ImportFolderPattern::instrumentZoneMic;
    }

    if (depth2 > 0)
    {
        if (seg0MicScore > seg0PieceScore && seg1PieceScore > 0)
            return ImportFolderPattern::micInstrumentZone;
        if (seg1MicScore >= seg1ZoneScore)
            return ImportFolderPattern::instrumentMic;
        return ImportFolderPattern::instrumentZoneMic;
    }

    if (depth1 > 0 && seg0MicScore > seg0PieceScore)
        return ImportFolderPattern::micInstrumentZone;

    return ImportFolderPattern::filenameTokens;
}

} // namespace

//==============================================================================
const char *SmartFolderImporter::patternDisplayName(ImportFolderPattern p) noexcept
{
    switch (p)
    {
        case ImportFolderPattern::autoDetect:
            return "Auto Detect";
        case ImportFolderPattern::instrumentZoneMic:
            return "Instrument / Zone / Mic";
        case ImportFolderPattern::instrumentMic:
            return "Instrument / Mic";
        case ImportFolderPattern::micInstrumentZone:
            return "Mic / Instrument / Zone";
        case ImportFolderPattern::filenameTokens:
            return "Filename Tokens";
    }
    return "Auto Detect";
}

ImportPlan SmartFolderImporter::scanDirectory(const std::string &rootDir, ImportFolderPattern pattern)
{
    ImportPlan plan;
    plan.rootDirectory = rootDir;
    plan.requestedPattern = pattern;

    std::error_code ec;
    if (rootDir.empty() || !fs::exists(rootDir, ec) || !fs::is_directory(rootDir, ec))
        return plan;

    const fs::path rootPath = fs::absolute(rootDir, ec);
    std::map<int, int> sampleRateHistogram;

    for (const auto &entry :
         fs::recursive_directory_iterator(rootPath, fs::directory_options::skip_permission_denied, ec))
    {
        if (!entry.is_regular_file(ec))
            continue;
        if (!isAudioExtension(entry.path()))
            continue;

        ScannedAudioFile sf;
        sf.fullPath = entry.path().string();
        sf.fileName = entry.path().filename().string();

        const auto rel = fs::relative(entry.path(), rootPath, ec);
        sf.relPath = rel.generic_string();
        const auto relParent = rel.parent_path();
        for (const auto &segPath : relParent)
        {
            const std::string seg = segPath.string();
            if (!seg.empty() && seg != ".")
                sf.dirSegments.push_back(seg);
        }

        sf.wavInfo = probeWavHeader(sf.fullPath);
        if (!sf.wavInfo.valid)
        {
            const auto sz = fs::file_size(entry.path(), ec);
            if (!ec)
                sf.wavInfo.fileSizeBytes = static_cast<int64_t>(sz);
        }
        else if (sf.wavInfo.sampleRate > 0)
        {
            sampleRateHistogram[sf.wavInfo.sampleRate]++;
        }

        plan.totalBytes += sf.wavInfo.fileSizeBytes;
        plan.rawFiles.push_back(std::move(sf));
    }

    std::stable_sort(plan.rawFiles.begin(),
                     plan.rawFiles.end(),
                     [](const ScannedAudioFile &a, const ScannedAudioFile &b) { return a.relPath < b.relPath; });

    plan.totalAudioFiles = static_cast<int>(plan.rawFiles.size());

    int bestSr = 48000, bestSrCount = 0;
    for (const auto &[sr, cnt] : sampleRateHistogram)
    {
        if (cnt > bestSrCount)
        {
            bestSr = sr;
            bestSrCount = cnt;
        }
    }
    plan.detectedSampleRate = bestSr;

    reparsePlan(plan, pattern);
    return plan;
}

void SmartFolderImporter::reparsePlan(ImportPlan &plan, ImportFolderPattern pattern)
{
    plan.requestedPattern = pattern;
    plan.mics.clear();
    plan.pieces.clear();

    if (plan.rawFiles.empty())
        return;

    const ImportFolderPattern activePattern =
        (pattern == ImportFolderPattern::autoDetect) ? detectBestPattern(plan.rawFiles) : pattern;
    plan.detectedPattern = activePattern;

    struct ClassifiedFile
    {
        const ScannedAudioFile *src = nullptr;
        std::string pieceName;
        std::string pieceId;
        std::string zoneName;
        std::string micTitle;
        std::string micId;
        int vel1Based = 1;
        int rr0Based = 0;
        bool hasVel = false;
        bool hasRr = false;
    };

    std::vector<ClassifiedFile> classified;
    classified.reserve(plan.rawFiles.size());

    for (const auto &sf : plan.rawFiles)
    {
        ClassifiedFile cf;
        cf.src = &sf;

        std::string parsedZone, parsedInst;
        bool hasZone = false;
        parseVelAndRr(sf.fullPath, cf.vel1Based, cf.rr0Based, cf.hasVel, cf.hasRr, parsedZone, hasZone, parsedInst);

        const size_t d = sf.dirSegments.size();
        size_t usedDirSegs = 0;

        switch (activePattern)
        {
            case ImportFolderPattern::instrumentZoneMic:
            case ImportFolderPattern::autoDetect:
            {
                if (d >= 3)
                {
                    cf.pieceName = cleanLabel(sf.dirSegments[0]);
                    cf.zoneName = cleanLabel(sf.dirSegments[1]);
                    cf.micTitle = cleanLabel(sf.dirSegments[2]);
                    usedDirSegs = 3;
                }
                else if (d == 2)
                {
                    cf.pieceName = cleanLabel(sf.dirSegments[0]);
                    if (looksLikeAnyMicName(sf.dirSegments[1]) && !looksLikeZoneName(sf.dirSegments[1]))
                    {
                        cf.zoneName = hasZone ? parsedZone : "head";
                        cf.micTitle = cleanLabel(sf.dirSegments[1]);
                    }
                    else
                    {
                        cf.zoneName = cleanLabel(sf.dirSegments[1]);
                        cf.micTitle = extractMicTokenFromStem(fs::path(sf.fileName).stem().string());
                    }
                    usedDirSegs = 2;
                }
                else if (d == 1)
                {
                    cf.pieceName = cleanLabel(sf.dirSegments[0]);
                    cf.zoneName = hasZone ? parsedZone : "head";
                    cf.micTitle = extractMicTokenFromStem(fs::path(sf.fileName).stem().string());
                    usedDirSegs = 1;
                }
                else
                {
                    cf.pieceName = cleanLabel(parsedInst);
                    cf.zoneName = hasZone ? parsedZone : "head";
                    cf.micTitle = extractMicTokenFromStem(fs::path(sf.fileName).stem().string());
                }
                break;
            }
            case ImportFolderPattern::instrumentMic:
            {
                if (d >= 2)
                {
                    cf.pieceName = cleanLabel(sf.dirSegments[0]);
                    cf.micTitle = cleanLabel(sf.dirSegments[1]);
                    cf.zoneName = (d >= 3) ? cleanLabel(sf.dirSegments[2]) : (hasZone ? parsedZone : "head");
                    usedDirSegs = (d >= 3) ? 3 : 2;
                }
                else if (d == 1)
                {
                    cf.pieceName = cleanLabel(sf.dirSegments[0]);
                    cf.micTitle = extractMicTokenFromStem(fs::path(sf.fileName).stem().string());
                    cf.zoneName = hasZone ? parsedZone : "head";
                    usedDirSegs = 1;
                }
                else
                {
                    cf.pieceName = cleanLabel(parsedInst);
                    cf.micTitle = extractMicTokenFromStem(fs::path(sf.fileName).stem().string());
                    cf.zoneName = hasZone ? parsedZone : "head";
                }
                break;
            }
            case ImportFolderPattern::micInstrumentZone:
            {
                if (d >= 3)
                {
                    cf.micTitle = cleanLabel(sf.dirSegments[0]);
                    cf.pieceName = cleanLabel(sf.dirSegments[1]);
                    cf.zoneName = cleanLabel(sf.dirSegments[2]);
                    usedDirSegs = 3;
                }
                else if (d == 2)
                {
                    cf.micTitle = cleanLabel(sf.dirSegments[0]);
                    cf.pieceName = cleanLabel(sf.dirSegments[1]);
                    cf.zoneName = hasZone ? parsedZone : "head";
                    usedDirSegs = 2;
                }
                else if (d == 1)
                {
                    cf.micTitle = cleanLabel(sf.dirSegments[0]);
                    cf.pieceName = cleanLabel(parsedInst);
                    cf.zoneName = hasZone ? parsedZone : "head";
                    usedDirSegs = 1;
                }
                else
                {
                    cf.micTitle = extractMicTokenFromStem(fs::path(sf.fileName).stem().string());
                    cf.pieceName = cleanLabel(parsedInst);
                    cf.zoneName = hasZone ? parsedZone : "head";
                }
                break;
            }
            case ImportFolderPattern::filenameTokens:
            {
                cf.pieceName = (d >= 1 && looksLikePieceName(sf.dirSegments[0])) ? cleanLabel(sf.dirSegments[0])
                                                                                 : cleanLabel(parsedInst);
                cf.zoneName = hasZone ? parsedZone : "head";
                cf.micTitle = extractMicTokenFromStem(fs::path(sf.fileName).stem().string());
                usedDirSegs = (d >= 1 && looksLikePieceName(sf.dirSegments[0])) ? 1 : 0;
                break;
            }
        }

        // Inherit Velocity / Round-Robin from any deeper subdirectories (e.g. Piece/Zone/Mic/RR2/v01.wav)
        if ((!cf.hasVel || !cf.hasRr) && d > usedDirSegs)
        {
            for (size_t segIdx = d; segIdx > usedDirSegs; --segIdx)
            {
                auto segInfo = parseSampleFilename(sf.dirSegments[segIdx - 1] + ".wav");
                if (!cf.hasRr && segInfo.hasExplicitRoundRobin)
                {
                    cf.rr0Based = segInfo.roundRobin;
                    cf.hasRr = true;
                }
                if (!cf.hasVel && segInfo.hasExplicitVelocity)
                {
                    cf.vel1Based = segInfo.velocityLevel;
                    cf.hasVel = true;
                }
            }
        }

        if (cf.pieceName.empty())
            cf.pieceName = "Piece";
        if (cf.zoneName.empty())
            cf.zoneName = "head";
        if (cf.micTitle.empty())
            cf.micTitle = "Close";

        cf.pieceId = sanitizeId(cf.pieceName);
        cf.micId = sanitizeId(cf.micTitle);
        classified.push_back(std::move(cf));
    }

    // Collect Mic statistics & auto-classify Shared vs Piece-Local + Stereo vs Mono
    std::map<std::string, size_t> micIdxMap;
    std::map<std::string, std::set<std::string>> micPiecesSet;
    for (const auto &cf : classified)
    {
        auto it = micIdxMap.find(cf.micId);
        if (it == micIdxMap.end())
        {
            micIdxMap[cf.micId] = plan.mics.size();
            PlannedMic pm;
            pm.id = cf.micId;
            pm.title = cf.micTitle;
            pm.stereo = (cf.src->wavInfo.valid && cf.src->wavInfo.numChannels >= 2);
            pm.fileCount = 1;
            plan.mics.push_back(std::move(pm));
        }
        else
        {
            auto &pm = plan.mics[it->second];
            pm.fileCount++;
            if (cf.src->wavInfo.valid && cf.src->wavInfo.numChannels >= 2)
                pm.stereo = true;
        }
        micPiecesSet[cf.micId].insert(cf.pieceId);
    }

    for (auto &pm : plan.mics)
    {
        const auto &pset = micPiecesSet[pm.id];
        pm.seenOnPieces.assign(pset.begin(), pset.end());
        if (pset.size() >= 2 || looksLikeSharedMicName(pm.title) || looksLikeSharedMicName(pm.id))
        {
            pm.scope = "shared";
            pm.ownerPieceId.clear();
        }
        else
        {
            pm.scope = "piece";
            pm.ownerPieceId = !pm.seenOnPieces.empty() ? pm.seenOnPieces.front() : "";
        }
    }

    // Group files into Piece -> Zone -> merged multi-mic Hits
    std::map<std::string, size_t> pieceIdxMap;
    // Key: (pieceId, zoneKey) -> list of ClassifiedFile*
    std::map<std::pair<std::string, std::string>, std::vector<const ClassifiedFile *>> zoneFilesMap;
    std::vector<std::pair<std::string, std::string>> zoneOrder;

    for (const auto &cf : classified)
    {
        if (pieceIdxMap.find(cf.pieceId) == pieceIdxMap.end())
        {
            pieceIdxMap[cf.pieceId] = plan.pieces.size();
            PlannedPiece pp;
            pp.id = cf.pieceId;
            pp.name = cf.pieceName;
            pp.graphicId = guessGraphicForPiece(cf.pieceName);
            plan.pieces.push_back(std::move(pp));
        }
        const std::string zKey = toLowerCopy(cf.zoneName);
        auto k = std::make_pair(cf.pieceId, zKey);
        if (zoneFilesMap.find(k) == zoneFilesMap.end())
            zoneOrder.push_back(k);
        zoneFilesMap[k].push_back(&cf);
    }

    int fallbackMidiNote = 60;
    for (const auto &key : zoneOrder)
    {
        const auto &zFiles = zoneFilesMap[key];
        if (zFiles.empty())
            continue;

        auto &pp = plan.pieces[pieceIdxMap[key.first]];
        PlannedZone pz;
        pz.name = zFiles.front()->zoneName;
        pz.defaultMidiNote = defaultMidiNoteForPieceZone(pp.id, pz.name, fallbackMidiNote++);

        // Group files inside this zone by mic so we can align all round robins & velocities cleanly
        std::map<std::string, std::vector<const ClassifiedFile *>> byMic;
        std::set<int> uniqueVels;
        std::set<int> uniqueRrs;
        bool anyExplicitVel = false;
        bool anyExplicitRr = false;

        for (const auto *cf : zFiles)
        {
            byMic[cf->micId].push_back(cf);
            if (cf->hasVel)
            {
                anyExplicitVel = true;
                uniqueVels.insert(cf->vel1Based);
            }
            if (cf->hasRr)
            {
                anyExplicitRr = true;
                uniqueRrs.insert(cf->rr0Based);
            }
        }

        for (const auto &[mId, _] : byMic)
            pz.micIdsPresent.push_back(mId);

        // Map distinct velocity numbers to compact 0-based rows (handles 1..13, 0..7, sparse MIDI 20/60/127, pp/mf/ff)
        std::map<int, int> velToRow;
        if (anyExplicitVel && !uniqueVels.empty())
        {
            std::vector<int> sortedVels(uniqueVels.begin(), uniqueVels.end());
            for (size_t i = 0; i < sortedVels.size(); ++i)
            {
                const int row =
                    (sortedVels.size() <= 32)
                        ? static_cast<int>(i)
                        : std::clamp(static_cast<int>((i * 31) / std::max<size_t>(1, sortedVels.size() - 1)), 0, 31);
                velToRow[sortedVels[i]] = row;
            }
        }

        // Map distinct explicit RR indices to compact 0-based columns (0..15)
        std::map<int, int> rrToCol;
        if (anyExplicitRr && !uniqueRrs.empty())
        {
            std::vector<int> sortedRrs(uniqueRrs.begin(), uniqueRrs.end());
            for (size_t i = 0; i < sortedRrs.size(); ++i)
                rrToCol[sortedRrs[i]] = std::clamp(static_cast<int>(i), 0, 15);
        }

        int fallbackRrCount = 1;
        if (!anyExplicitVel && !anyExplicitRr)
        {
            size_t maxPerMic = 1;
            for (const auto &[_, vec] : byMic)
                maxPerMic = std::max(maxPerMic, vec.size());
            fallbackRrCount = (maxPerMic >= 8) ? 4 : (maxPerMic >= 4 ? 2 : 1);
        }

        // Merge all mics into aligned (velLayer, rr) EditableHits with collision-free RR auto-expansion!
        std::map<std::pair<int, int>, size_t> hitAtCell;
        int maxUsedVel = 0;
        int maxUsedRr = 0;

        for (auto &[mId, mFiles] : byMic)
        {
            std::stable_sort(mFiles.begin(),
                             mFiles.end(),
                             [](const ClassifiedFile *a, const ClassifiedFile *b)
                             { return naturalLess(a->src->relPath, b->src->relPath); });

            // Track cells already populated by THIS mic so multiple round robins at the same velocity
            // NEVER overwrite each other and instead populate sequential RR columns (RR1, RR2, RR3...)!
            std::set<std::pair<int, int>> claimedByMic;
            std::map<int, int> nextRowForRr;

            // Place files with explicit RR first when velocities are explicit so their columns stay exact,
            // then place any files without explicit RR into the next available RR column for that velocity.
            std::vector<const ClassifiedFile *> orderedFiles;
            orderedFiles.reserve(mFiles.size());
            if (anyExplicitVel && anyExplicitRr)
            {
                for (const auto *cf : mFiles)
                    if (cf->hasRr)
                        orderedFiles.push_back(cf);
                for (const auto *cf : mFiles)
                    if (!cf->hasRr)
                        orderedFiles.push_back(cf);
            }
            else
            {
                orderedFiles = mFiles;
            }

            for (size_t idx = 0; idx < orderedFiles.size(); ++idx)
            {
                const auto *cf = orderedFiles[idx];
                int vl = 0;
                int rr = 0;

                if (anyExplicitVel && cf->hasVel)
                {
                    auto itV = velToRow.find(cf->vel1Based);
                    vl = (itV != velToRow.end()) ? itV->second : std::clamp(cf->vel1Based - 1, 0, 31);
                    if (cf->hasRr)
                    {
                        auto itR = rrToCol.find(cf->rr0Based);
                        rr = (itR != rrToCol.end()) ? itR->second : std::clamp(cf->rr0Based, 0, 15);
                    }
                    else
                    {
                        rr = 0;
                    }
                    while (claimedByMic.count({vl, rr}) > 0 && rr < 15)
                        ++rr;
                }
                else if (anyExplicitRr && cf->hasRr)
                {
                    auto itR = rrToCol.find(cf->rr0Based);
                    rr = (itR != rrToCol.end()) ? itR->second : std::clamp(cf->rr0Based, 0, 15);
                    vl = std::clamp(nextRowForRr[rr]++, 0, 31);
                    while (claimedByMic.count({vl, rr}) > 0 && vl < 31)
                        ++vl;
                }
                else
                {
                    vl = std::clamp(static_cast<int>(idx) / std::max(1, fallbackRrCount), 0, 31);
                    rr = std::clamp(static_cast<int>(idx) % std::max(1, fallbackRrCount), 0, 15);
                    while (claimedByMic.count({vl, rr}) > 0 && rr < 15)
                        ++rr;
                }

                claimedByMic.insert({vl, rr});
                maxUsedVel = std::max(maxUsedVel, vl);
                maxUsedRr = std::max(maxUsedRr, rr);

                EditableMicSample ms;
                ms.mic = mId;
                ms.fileName = cf->src->fileName;
                ms.sourceDiskPath = cf->src->fullPath;
                ms.fileChannel = 0;
                ms.wavChannels = cf->src->wavInfo.valid ? cf->src->wavInfo.numChannels : 1;

                const auto cellKey = std::make_pair(vl, rr);
                auto hitIt = hitAtCell.find(cellKey);
                if (hitIt == hitAtCell.end())
                {
                    hitAtCell[cellKey] = pz.hits.size();
                    EditableHit h;
                    h.name = pp.id + "_" + sanitizeId(pz.name) + "_v" + std::to_string(vl + 1) + "_rr"
                             + std::to_string(rr + 1);
                    h.velocityLayerIndex = vl;
                    h.roundRobinIndex = rr;
                    h.power = 1.0f;
                    h.micSamples.push_back(std::move(ms));
                    pz.hits.push_back(std::move(h));
                }
                else
                {
                    auto &existing = pz.hits[hitIt->second];
                    if (auto *prevMs = existing.findMicSample(mId))
                        *prevMs = std::move(ms);
                    else
                        existing.micSamples.push_back(std::move(ms));
                }
            }
        }

        pz.numVelocityLayers = std::clamp(maxUsedVel + 1, 1, 32);
        pz.numRoundRobins = std::clamp(maxUsedRr + 1, 1, 16);

        // Assign smooth velocity power ramp based on final layer count
        for (auto &h : pz.hits)
        {
            const float t = (pz.numVelocityLayers > 1) ? static_cast<float>(h.velocityLayerIndex)
                                                             / static_cast<float>(pz.numVelocityLayers - 1)
                                                       : 1.0f;
            h.power = 0.12f + 0.88f * t;
        }

        // Keep hits ordered cleanly by (velocityLayerIndex, roundRobinIndex)
        std::stable_sort(pz.hits.begin(),
                         pz.hits.end(),
                         [](const EditableHit &a, const EditableHit &b)
                         {
                             if (a.velocityLayerIndex != b.velocityLayerIndex)
                                 return a.velocityLayerIndex < b.velocityLayerIndex;
                             return a.roundRobinIndex < b.roundRobinIndex;
                         });

        pp.zones.push_back(std::move(pz));
    }
}

int SmartFolderImporter::applyPlanToProject(GlorpKitProject &project, const ImportPlan &plan, bool replaceExisting)
{
    if (replaceExisting)
    {
        project.pieces.clear();
        project.mics.clear();
        project.sampleRate = plan.detectedSampleRate;
        if (!plan.rootDirectory.empty())
        {
            const auto stem = cleanLabel(fs::path(plan.rootDirectory).filename().string());
            if (!stem.empty())
                project.title = stem;
        }
    }

    std::set<std::string> includedMicIds;
    for (const auto &pm : plan.mics)
    {
        if (!pm.included)
            continue;
        includedMicIds.insert(pm.id);
        const int idx = project.findOrCreateMic(pm.id, pm.title, pm.scope, pm.ownerPieceId, pm.stereo);
        if (idx >= 0)
        {
            auto &m = project.mics[static_cast<size_t>(idx)];
            m.title = pm.title;
            m.scope = pm.scope;
            m.ownerPieceId = (pm.scope == "piece") ? pm.ownerPieceId : "";
            m.stereo = pm.stereo;
        }
    }

    int importedFiles = 0;

    for (const auto &pp : plan.pieces)
    {
        if (!pp.included)
            continue;

        // Find or create piece
        int pieceIdx = -1;
        for (size_t i = 0; i < project.pieces.size(); ++i)
        {
            if (sanitizeId(project.pieces[i].id) == pp.id || sanitizeId(project.pieces[i].name) == pp.id)
            {
                pieceIdx = static_cast<int>(i);
                break;
            }
        }

        if (pieceIdx < 0)
        {
            pieceIdx = project.addPieceWithAutoLayout(pp.name, pp.graphicId);
            project.pieces[static_cast<size_t>(pieceIdx)].id = pp.id;
            project.pieces[static_cast<size_t>(pieceIdx)].name = pp.name;
            project.pieces[static_cast<size_t>(pieceIdx)].zones.clear();
        }

        auto &destPiece = project.pieces[static_cast<size_t>(pieceIdx)];

        for (const auto &pz : pp.zones)
        {
            if (!pz.included)
                continue;

            // Find or create zone
            int zoneIdx = -1;
            for (size_t zi = 0; zi < destPiece.zones.size(); ++zi)
            {
                if (toLowerCopy(destPiece.zones[zi].name) == toLowerCopy(pz.name))
                {
                    zoneIdx = static_cast<int>(zi);
                    break;
                }
            }

            if (zoneIdx < 0)
            {
                EditableZone nz;
                nz.name = pz.name;
                nz.graphicId = destPiece.graphicId;
                nz.setNotesList({pz.defaultMidiNote});
                nz.numVelocityLayers = pz.numVelocityLayers;
                nz.numRoundRobins = pz.numRoundRobins;
                zoneIdx = static_cast<int>(destPiece.zones.size());
                destPiece.zones.push_back(std::move(nz));
            }

            auto &destZone = destPiece.zones[static_cast<size_t>(zoneIdx)];
            destZone.numVelocityLayers = std::clamp(std::max(destZone.numVelocityLayers, pz.numVelocityLayers), 1, 32);
            destZone.numRoundRobins = std::clamp(std::max(destZone.numRoundRobins, pz.numRoundRobins), 1, 16);

            for (const auto &srcHit : pz.hits)
            {
                EditableHit *targetHit = nullptr;
                for (auto &dh : destZone.hits)
                {
                    if (dh.velocityLayerIndex == srcHit.velocityLayerIndex
                        && dh.roundRobinIndex == srcHit.roundRobinIndex)
                    {
                        targetHit = &dh;
                        break;
                    }
                }

                if (targetHit == nullptr)
                {
                    EditableHit nh;
                    nh.name = srcHit.name;
                    nh.power = srcHit.power;
                    nh.velocityLayerIndex = srcHit.velocityLayerIndex;
                    nh.roundRobinIndex = srcHit.roundRobinIndex;
                    destZone.hits.push_back(std::move(nh));
                    targetHit = &destZone.hits.back();
                }

                for (const auto &ms : srcHit.micSamples)
                {
                    if (!includedMicIds.empty() && includedMicIds.count(ms.mic) == 0)
                        continue;
                    if (auto *existingMs = targetHit->findMicSample(ms.mic))
                        *existingMs = ms;
                    else
                        targetHit->micSamples.push_back(ms);
                    ++importedFiles;
                }
            }
        }

        if (destPiece.zones.empty())
        {
            EditableZone fallback;
            fallback.name = "head";
            fallback.graphicId = destPiece.graphicId;
            fallback.setNotesList({36});
            destPiece.zones.push_back(std::move(fallback));
        }
    }

    if (project.mics.empty())
        project.mics.push_back({"close", "Close Mic (Direct)", 1.0f, 0.0f, false, false, 0, "shared", ""});

    // Keep all imported mics on Main 1/2 (bus 0) by default so newly packed kits play out of the box
    // in both stereo and multi-out hosts; users can click "Auto-Assign Buses" in MICS when needed.
    project.normalizeZOrders();
    return importedFiles;
}

} // namespace glorp
