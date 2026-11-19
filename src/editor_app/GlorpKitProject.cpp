/*
    GlorpKitProject.cpp - Editable in-memory project model for GlorpKitEditor.
*/

#include "GlorpKitProject.h"
#include "../core/GlorpKitWriter.h"
#include "../core/SampleCache.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

namespace glorp
{

namespace
{
uint16_t readLE16(const uint8_t *p) noexcept
{
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

uint32_t readLE32(const uint8_t *p) noexcept
{
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16)
           | (static_cast<uint32_t>(p[3]) << 24);
}

std::string encodeBase64(const std::vector<uint8_t> &bytes)
{
    static constexpr char kTable[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((bytes.size() + 2) / 3) * 4);
    size_t i = 0;
    while (i + 2 < bytes.size())
    {
        const uint32_t v = (static_cast<uint32_t>(bytes[i]) << 16) | (static_cast<uint32_t>(bytes[i + 1]) << 8)
                           | static_cast<uint32_t>(bytes[i + 2]);
        out.push_back(kTable[(v >> 18) & 63]);
        out.push_back(kTable[(v >> 12) & 63]);
        out.push_back(kTable[(v >> 6) & 63]);
        out.push_back(kTable[v & 63]);
        i += 3;
    }
    if (i < bytes.size())
    {
        uint32_t v = static_cast<uint32_t>(bytes[i]) << 16;
        if (i + 1 < bytes.size())
            v |= static_cast<uint32_t>(bytes[i + 1]) << 8;
        out.push_back(kTable[(v >> 18) & 63]);
        out.push_back(kTable[(v >> 12) & 63]);
        out.push_back(i + 1 < bytes.size() ? kTable[(v >> 6) & 63] : '=');
        out.push_back('=');
    }
    return out;
}

std::vector<uint8_t> decodeBase64(const std::string &b64)
{
    auto val = [](unsigned char c) -> int
    {
        if (c >= 'A' && c <= 'Z')
            return c - 'A';
        if (c >= 'a' && c <= 'z')
            return c - 'a' + 26;
        if (c >= '0' && c <= '9')
            return c - '0' + 52;
        if (c == '+')
            return 62;
        if (c == '/')
            return 63;
        return -1;
    };
    std::vector<uint8_t> out;
    out.reserve((b64.size() * 3) / 4);
    int buf = 0;
    int bits = 0;
    for (unsigned char c : b64)
    {
        if (c == '=')
            break;
        const int v = val(c);
        if (v < 0)
            continue;
        buf = (buf << 6) | v;
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((buf >> bits) & 0xff));
        }
    }
    return out;
}

std::string escapeXml(const std::string &s)
{
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s)
    {
        switch (c)
        {
            case '&':
                out += "&amp;";
                break;
            case '<':
                out += "&lt;";
                break;
            case '>':
                out += "&gt;";
                break;
            case '"':
                out += "&quot;";
                break;
            case '\'':
                out += "&apos;";
                break;
            default:
                out += c;
                break;
        }
    }
    return out;
}

constexpr DefaultPieceLayout kDefaultPieces[] = {
    {"kick", "Kick 22\" Maple", "kick", 0, "none", -155.2f, -329.7f, 345.0f, 1, 36},
    {"ftom", "Floor Tom 16\"", "ftom", 3, "none", 107.2f, -272.1f, 195.0f, 2, 43},
    {"tom2", "Mid Tom 12\"", "tom2", 3, "none", 15.9f, -408.0f, 155.0f, 3, 47},
    {"tom1", "High Tom 10\"", "tom1", 3, "none", -122.6f, -420.7f, 138.0f, 4, 48},
    {"snare", "Snare 14x6.5 Brass", "snare", 1, "none", -212.7f, -259.5f, 180.0f, 5, 38},
    {"hihat", "Hi-Hat 14\" Custom", "hihat", 2, "hihat", -299.6f, -404.7f, 160.0f, 6, 42},
    {"ride", "Ride Cymbal 20\"", "ride", 5, "none", 77.7f, -507.0f, 210.0f, 7, 51},
    {"crash2", "Crash 2 (Right)", "crash2", 4, "crash2", 187.3f, -420.8f, 205.0f, 8, 57},
    {"crash1", "Crash 1 (Left)", "crash1", 4, "crash1", -235.0f, -502.9f, 190.0f, 9, 49},
};
} // namespace

std::string sanitizeId(const std::string &raw)
{
    std::string out;
    for (char ch : raw)
    {
        unsigned char c = static_cast<unsigned char>(ch);
        if (std::isalnum(c))
            out += static_cast<char>(std::tolower(c));
        else if (c == '-' || c == '_')
            out += static_cast<char>(c);
    }
    return out.empty() ? "piece" : out;
}

const DefaultPieceLayout *findDefaultPieceLayout(const std::string &idOrName)
{
    std::string low = sanitizeId(idOrName);
    for (const auto &d : kDefaultPieces)
        if (low.find(d.id) != std::string::npos || std::string(d.id).find(low) != std::string::npos)
            return &d;

    if (low.find("floor") != std::string::npos || low.find("tom3") != std::string::npos
        || low.find("tom16") != std::string::npos)
        return &kDefaultPieces[1];
    return nullptr;
}

//==============================================================================
WavHeaderInfo probeWavHeader(const std::string &filePath)
{
    WavHeaderInfo info;
    std::error_code ec;
    const auto sz = fs::file_size(filePath, ec);
    if (!ec)
        info.fileSizeBytes = static_cast<int64_t>(sz);

    std::ifstream f(filePath, std::ios::binary);
    if (!f.is_open())
        return info;

    uint8_t riff[12] = {};
    if (!f.read(reinterpret_cast<char *>(riff), 12))
        return info;
    if (std::memcmp(riff, "RIFF", 4) != 0 || std::memcmp(riff + 8, "WAVE", 4) != 0)
        return info;

    // Walk chunks to locate "fmt " (handles JUNK / bext / LIST chunks safely)
    for (int iter = 0; iter < 32 && f.good(); ++iter)
    {
        uint8_t chHdr[8] = {};
        if (!f.read(reinterpret_cast<char *>(chHdr), 8))
            break;
        const uint32_t chunkSize = readLE32(chHdr + 4);
        if (std::memcmp(chHdr, "fmt ", 4) == 0 && chunkSize >= 16)
        {
            uint8_t fmt[16] = {};
            if (f.read(reinterpret_cast<char *>(fmt), 16))
            {
                info.numChannels = std::max(1, static_cast<int>(readLE16(fmt + 2)));
                info.sampleRate = static_cast<int>(readLE32(fmt + 4));
                info.bitsPerSample = static_cast<int>(readLE16(fmt + 14));
                info.valid = (info.sampleRate > 0);
            }
            break;
        }
        const int64_t skip = static_cast<int64_t>(chunkSize) + (chunkSize & 1u);
        f.seekg(skip, std::ios::cur);
    }

    return info;
}

EditableMicSample *EditableHit::findMicSample(const std::string &micName)
{
    for (auto &ms : micSamples)
        if (ms.mic == micName)
            return &ms;
    return nullptr;
}

const EditableMicSample *EditableHit::findMicSample(const std::string &micName) const
{
    for (const auto &ms : micSamples)
        if (ms.mic == micName)
            return &ms;
    return nullptr;
}

std::vector<int> EditableZone::getAllNotes() const
{
    std::vector<int> out;
    auto pushUnique = [&](int n)
    {
        if (n >= 0 && n <= 127 && std::find(out.begin(), out.end(), n) == out.end())
            out.push_back(n);
    };
    pushUnique(note);
    pushUnique(altNote);
    for (int n : extraNotes)
        pushUnique(n);
    return out;
}

void EditableZone::setNotesList(const std::vector<int> &allNotes)
{
    std::vector<int> unique;
    for (int n : allNotes)
        if (n >= 0 && n <= 127 && std::find(unique.begin(), unique.end(), n) == unique.end())
            unique.push_back(n);

    note = !unique.empty() ? unique[0] : -1;
    altNote = unique.size() >= 2 ? unique[1] : -1;
    extraNotes.clear();
    for (size_t i = 2; i < unique.size(); ++i)
        extraNotes.push_back(unique[i]);
}

void EditableZone::addMidiNote(int midiNote)
{
    if (midiNote < 0 || midiNote > 127)
        return;
    auto all = getAllNotes();
    if (std::find(all.begin(), all.end(), midiNote) == all.end())
        all.push_back(midiNote);
    setNotesList(all);
}

void EditableZone::removeMidiNote(int midiNote)
{
    auto all = getAllNotes();
    all.erase(std::remove(all.begin(), all.end(), midiNote), all.end());
    setNotesList(all);
}

void EditableZone::replacePrimaryMidiNote(int midiNote)
{
    if (midiNote < 0 || midiNote > 127)
        return;
    auto all = getAllNotes();
    all.erase(std::remove(all.begin(), all.end(), midiNote), all.end());
    if (all.empty())
        all.push_back(midiNote);
    else
        all[0] = midiNote;
    setNotesList(all);
}

//==============================================================================
namespace
{
bool isAllDigits(const std::string &s)
{
    if (s.empty())
        return false;
    for (char c : s)
        if (!std::isdigit(static_cast<unsigned char>(c)))
            return false;
    return true;
}

bool naturalLessStr(const std::string &a, const std::string &b)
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
            // Strip leading zeros for numeric value comparison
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
} // namespace

ParsedSampleInfo parseSampleFilename(const std::string &filenameOrPath)
{
    ParsedSampleInfo info;
    info.rawPath = filenameOrPath;
    fs::path p(filenameOrPath);
    info.fileName = p.filename().string();
    std::string stem = p.stem().string();

    auto trim = [](std::string s) -> std::string
    {
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
            s.erase(s.begin());
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
            s.pop_back();
        return s;
    };

    auto toLower = [](std::string s) -> std::string
    {
        for (char &ch : s)
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return s;
    };

    stem = trim(stem);

    // Tokenize stem on standard filename delimiters without discarding trailing tokens.
    struct Tok
    {
        std::string raw;
        std::string low;
    };
    std::vector<Tok> tokens;
    {
        auto isSep = [](char c)
        { return c == ' ' || c == '_' || c == '-' || c == '.' || c == '(' || c == ')' || c == '[' || c == ']'; };
        size_t pos = 0;
        while (pos < stem.size())
        {
            while (pos < stem.size() && isSep(stem[pos]))
                ++pos;
            const size_t start = pos;
            while (pos < stem.size() && !isSep(stem[pos]))
                ++pos;
            if (pos > start)
            {
                Tok t;
                t.raw = stem.substr(start, pos - start);
                t.low = toLower(t.raw);
                tokens.push_back(std::move(t));
            }
        }
    }

    std::vector<bool> consumed(tokens.size(), false);
    int velTokenIdx = -1;
    int rrTokenIdx = -1;

    auto parseIntSafe = [](const std::string &s, int &out) -> bool
    {
        if (!isAllDigits(s) || s.size() > 6)
            return false;
        try
        {
            out = std::stoi(s);
            return true;
        }
        catch (...)
        {
            return false;
        }
    };

    // Pass 0: Combined single-token vel+RR forms:
    //   e.g. "v01rr2", "vel12rr4", "v3r2", "v01a", "vel2b", "01a", "12d", "a01", "b12"
    for (int i = static_cast<int>(tokens.size()) - 1; i >= 0; --i)
    {
        const std::string &tl = tokens[static_cast<size_t>(i)].low;

        // Pattern: (vel|vl|v)<digits>(rr|r)<digits>
        size_t pfxLen = 0;
        if (tl.rfind("vel", 0) == 0)
            pfxLen = 3;
        else if (tl.rfind("vl", 0) == 0)
            pfxLen = 2;
        else if (tl.size() >= 3 && tl[0] == 'v' && std::isdigit(static_cast<unsigned char>(tl[1])))
            pfxLen = 1;

        if (pfxLen > 0)
        {
            size_t d1End = pfxLen;
            while (d1End < tl.size() && std::isdigit(static_cast<unsigned char>(tl[d1End])))
                ++d1End;
            if (d1End > pfxLen && d1End < tl.size())
            {
                const std::string rest = tl.substr(d1End);
                int vNum = 0, rNum = 0;
                if (parseIntSafe(tl.substr(pfxLen, d1End - pfxLen), vNum))
                {
                    if ((rest.rfind("rr", 0) == 0 && parseIntSafe(rest.substr(2), rNum))
                        || (rest.rfind("r", 0) == 0 && rest.size() >= 2 && parseIntSafe(rest.substr(1), rNum)))
                    {
                        info.velocityLevel = vNum;
                        info.hasExplicitVelocity = true;
                        info.roundRobin = std::max(0, rNum >= 1 ? rNum - 1 : rNum);
                        info.hasExplicitRoundRobin = true;
                        consumed[static_cast<size_t>(i)] = true;
                        velTokenIdx = i;
                        rrTokenIdx = i;
                        break;
                    }
                    if (rest.size() == 1 && rest[0] >= 'a' && rest[0] <= 'h')
                    {
                        info.velocityLevel = vNum;
                        info.hasExplicitVelocity = true;
                        info.roundRobin = rest[0] - 'a';
                        info.hasExplicitRoundRobin = true;
                        consumed[static_cast<size_t>(i)] = true;
                        velTokenIdx = i;
                        rrTokenIdx = i;
                        break;
                    }
                }
            }
        }

        // Pattern: <digits><a-h> (e.g. "01a", "12d")
        if (!info.hasExplicitVelocity && !info.hasExplicitRoundRobin && tl.size() >= 2 && tl.size() <= 4
            && tl.back() >= 'a' && tl.back() <= 'h' && isAllDigits(tl.substr(0, tl.size() - 1)))
        {
            int vNum = 0;
            if (parseIntSafe(tl.substr(0, tl.size() - 1), vNum) && vNum >= 0 && vNum <= 127)
            {
                info.velocityLevel = vNum;
                info.hasExplicitVelocity = true;
                info.roundRobin = tl.back() - 'a';
                info.hasExplicitRoundRobin = true;
                consumed[static_cast<size_t>(i)] = true;
                velTokenIdx = i;
                rrTokenIdx = i;
                break;
            }
        }

        // Pattern: <a-h><digits> (e.g. "a01", "b12" with 1..32, avoiding mic names like c414/d112/e604/b52)
        if (!info.hasExplicitVelocity && !info.hasExplicitRoundRobin && tl.size() >= 2 && tl.size() <= 3 && tl[0] >= 'a'
            && tl[0] <= 'h' && isAllDigits(tl.substr(1)))
        {
            int vNum = 0;
            if (parseIntSafe(tl.substr(1), vNum) && vNum >= 1 && vNum <= 32)
            {
                info.velocityLevel = vNum;
                info.hasExplicitVelocity = true;
                info.roundRobin = tl[0] - 'a';
                info.hasExplicitRoundRobin = true;
                consumed[static_cast<size_t>(i)] = true;
                velTokenIdx = i;
                rrTokenIdx = i;
                break;
            }
        }
    }

    // Pass 1: Explicit Round-Robin tokens anywhere in stem:
    //   "rr1".."rr16", "r1".."r16", "take1", "tk1", "var1", "alt1", "hit1", "rnd1",
    //   and two-token forms like "rr 2", "take 3", "hit 2", "round robin 2"
    if (!info.hasExplicitRoundRobin)
    {
        for (int i = static_cast<int>(tokens.size()) - 1; i >= 0; --i)
        {
            if (consumed[static_cast<size_t>(i)])
                continue;
            const std::string &tl = tokens[static_cast<size_t>(i)].low;

            auto matchRrPrefix = [&](const char *pfx, int maxVal) -> bool
            {
                const size_t pl = std::strlen(pfx);
                if (tl.size() > pl && tl.rfind(pfx, 0) == 0)
                {
                    int n = 0;
                    if (parseIntSafe(tl.substr(pl), n) && n >= 0 && n <= maxVal)
                    {
                        info.roundRobin = (n >= 1) ? (n - 1) : 0;
                        info.hasExplicitRoundRobin = true;
                        consumed[static_cast<size_t>(i)] = true;
                        rrTokenIdx = i;
                        return true;
                    }
                }
                return false;
            };

            if (matchRrPrefix("rr", 32) || matchRrPrefix("take", 32) || matchRrPrefix("tk", 32)
                || matchRrPrefix("var", 32) || matchRrPrefix("alt", 32) || matchRrPrefix("hit", 32)
                || matchRrPrefix("rnd", 32))
                break;

            // Single 'r' + number (e.g. "r1".."r16")
            if (matchRrPrefix("r", 16))
                break;

            // Two-token forms: "rr" "2", "take" "2", "var" "2", "alt" "2", "hit" "2", "robin" "2"
            if (i > 0 && !consumed[static_cast<size_t>(i - 1)])
            {
                const std::string &prev = tokens[static_cast<size_t>(i - 1)].low;
                int n = 0;
                if ((prev == "rr" || prev == "take" || prev == "tk" || prev == "var" || prev == "alt" || prev == "hit"
                     || prev == "rnd" || prev == "robin")
                    && parseIntSafe(tl, n) && n >= 0 && n <= 32)
                {
                    info.roundRobin = (n >= 1) ? (n - 1) : 0;
                    info.hasExplicitRoundRobin = true;
                    consumed[static_cast<size_t>(i)] = true;
                    consumed[static_cast<size_t>(i - 1)] = true;
                    if (prev == "robin" && i >= 2 && tokens[static_cast<size_t>(i - 2)].low == "round")
                        consumed[static_cast<size_t>(i - 2)] = true;
                    rrTokenIdx = i - 1;
                    break;
                }
            }
        }
    }

    // Pass 2: Explicit Velocity tokens anywhere in stem:
    //   "vel01", "v01", "vl01", "lvl01", "level01", "dyn01", "layer01", or two-token "vel 1", "v 1", "layer 2"
    if (!info.hasExplicitVelocity)
    {
        for (int i = static_cast<int>(tokens.size()) - 1; i >= 0; --i)
        {
            if (consumed[static_cast<size_t>(i)])
                continue;
            const std::string &tl = tokens[static_cast<size_t>(i)].low;

            auto matchVelPrefix = [&](const char *pfx) -> bool
            {
                const size_t pl = std::strlen(pfx);
                if (tl.size() > pl && tl.rfind(pfx, 0) == 0)
                {
                    int n = 0;
                    if (parseIntSafe(tl.substr(pl), n) && n >= 0 && n <= 127)
                    {
                        info.velocityLevel = n;
                        info.hasExplicitVelocity = true;
                        consumed[static_cast<size_t>(i)] = true;
                        velTokenIdx = i;
                        return true;
                    }
                }
                return false;
            };

            if (matchVelPrefix("vel") || matchVelPrefix("level") || matchVelPrefix("layer") || matchVelPrefix("lvl")
                || matchVelPrefix("vl") || matchVelPrefix("dyn") || matchVelPrefix("v"))
                break;

            if (i > 0 && !consumed[static_cast<size_t>(i - 1)])
            {
                const std::string &prev = tokens[static_cast<size_t>(i - 1)].low;
                int n = 0;
                if ((prev == "vel" || prev == "v" || prev == "vl" || prev == "lvl" || prev == "level" || prev == "layer"
                     || prev == "dyn")
                    && parseIntSafe(tl, n) && n >= 0 && n <= 127)
                {
                    info.velocityLevel = n;
                    info.hasExplicitVelocity = true;
                    consumed[static_cast<size_t>(i)] = true;
                    consumed[static_cast<size_t>(i - 1)] = true;
                    velTokenIdx = i - 1;
                    break;
                }
            }
        }
    }

    // Pass 3: Letter Round-Robin tokens ("A".."H"), e.g. "ctr A 13", "v01_B", "Snare_01_C", "Kick_D"
    if (!info.hasExplicitRoundRobin)
    {
        for (int i = static_cast<int>(tokens.size()) - 1; i >= 0; --i)
        {
            if (consumed[static_cast<size_t>(i)])
                continue;
            const std::string &tl = tokens[static_cast<size_t>(i)].low;
            if (tl.size() == 1 && tl[0] >= 'a' && tl[0] <= 'h')
            {
                const bool isLast = (i == static_cast<int>(tokens.size()) - 1);
                const bool nextIsNumOrVel =
                    (i + 1 < static_cast<int>(tokens.size())
                     && (consumed[static_cast<size_t>(i + 1)] || isAllDigits(tokens[static_cast<size_t>(i + 1)].low)));
                const bool prevIsNumOrVel =
                    (i > 0
                     && (consumed[static_cast<size_t>(i - 1)] || isAllDigits(tokens[static_cast<size_t>(i - 1)].low)));
                if (isLast || nextIsNumOrVel || prevIsNumOrVel || tokens.size() == 1)
                {
                    info.roundRobin = tl[0] - 'a';
                    info.hasExplicitRoundRobin = true;
                    consumed[static_cast<size_t>(i)] = true;
                    rrTokenIdx = i;
                    break;
                }
            }
        }
    }

    // Pass 4: Dynamic velocity words (e.g. "pp", "soft", "mp", "mf", "med", "hard", "ff", "fff")
    // Checked before bare numbers so "Snare_Soft_1.wav" / "Snare_Soft_2.wav" treats Soft as velocity and 1/2 as RR!
    if (!info.hasExplicitVelocity)
    {
        for (int i = static_cast<int>(tokens.size()) - 1; i >= 0; --i)
        {
            if (consumed[static_cast<size_t>(i)])
                continue;
            const std::string &tl = tokens[static_cast<size_t>(i)].low;
            const std::string nextLow =
                (i + 1 < static_cast<int>(tokens.size())) ? tokens[static_cast<size_t>(i + 1)].low : "";
            const bool followedByDrum = (nextLow == "tom" || nextLow == "crash" || nextLow == "ride" || nextLow == "hat"
                                         || nextLow == "snare" || nextLow == "kick");

            int dynVel = -1;
            if (tl == "ppp" || tl == "pp")
                dynVel = 1;
            else if (tl == "soft" || tl == "ghost" || (tl == "p" && i > 0 && !followedByDrum))
                dynVel = 2;
            else if (tl == "mp")
                dynVel = 3;
            else if (tl == "mf" || tl == "med" || tl == "medium")
                dynVel = 4;
            else if (tl == "loud" || (tl == "f" && i > 0 && !followedByDrum))
                dynVel = 5;
            else if (tl == "ff" || tl == "hard")
                dynVel = 6;
            else if (tl == "fff" || tl == "max")
                dynVel = 7;

            if (dynVel > 0)
            {
                info.velocityLevel = dynVel;
                info.hasExplicitVelocity = true;
                consumed[static_cast<size_t>(i)] = true;
                velTokenIdx = i;
                break;
            }
        }
    }

    // Pass 5: Bare numeric tokens for remaining Velocity and/or Round Robin
    {
        auto isPieceIndexPrefix = [](const std::string &prev)
        {
            return prev == "tom" || prev == "crash" || prev == "ride" || prev == "rack" || prev == "floor"
                   || prev == "ftom" || prev == "splash" || prev == "china" || prev == "mic" || prev == "room"
                   || prev == "oh" || prev == "vers" || prev == "ver" || prev == "kit" || prev == "set";
        };

        std::vector<int> bareNumIndices;
        for (int i = 0; i < static_cast<int>(tokens.size()); ++i)
        {
            if (consumed[static_cast<size_t>(i)])
                continue;
            int n = 0;
            if (parseIntSafe(tokens[static_cast<size_t>(i)].low, n) && n >= 0 && n <= 127)
                bareNumIndices.push_back(i);
        }

        // Remove single-digit piece-index numbers (e.g. "Tom 1 05" -> skip "1" only when another velocity follows;
        // never skip zero-padded velocity numbers like "Tom 04 02")
        std::vector<int> candidateNums;
        for (size_t k = 0; k < bareNumIndices.size(); ++k)
        {
            const int idx = bareNumIndices[k];
            const std::string &tok = tokens[static_cast<size_t>(idx)].low;
            const bool singleDigitIndex = (tok.size() == 1 && tok[0] >= '1' && tok[0] <= '6');
            const bool hasLaterVel = (k + 1 < bareNumIndices.size()) || (velTokenIdx > idx);
            if (idx > 0 && singleDigitIndex && hasLaterVel
                && isPieceIndexPrefix(tokens[static_cast<size_t>(idx - 1)].low))
                continue;
            candidateNums.push_back(idx);
        }

        if (info.hasExplicitVelocity && !info.hasExplicitRoundRobin && !candidateNums.empty())
        {
            // e.g. "Snare_v01_1.wav", "Snare_Soft_2.wav", "Snare_v01 (3).wav" -> trailing bare number is RR
            const int idx = candidateNums.back();
            int n = 0;
            if (parseIntSafe(tokens[static_cast<size_t>(idx)].low, n) && n >= 0 && n <= 16
                && (idx > velTokenIdx || candidateNums.size() == 1))
            {
                info.roundRobin = (n >= 1) ? (n - 1) : 0;
                info.hasExplicitRoundRobin = true;
                consumed[static_cast<size_t>(idx)] = true;
                rrTokenIdx = idx;
            }
        }
        else if (!info.hasExplicitVelocity && info.hasExplicitRoundRobin && !candidateNums.empty())
        {
            // e.g. "Snare ctr A 13.wav", "Snare_01_RR2.wav", "Snare_RR2_01.wav" -> bare number is Velocity
            const int idx = candidateNums.back();
            int n = 0;
            if (parseIntSafe(tokens[static_cast<size_t>(idx)].low, n))
            {
                info.velocityLevel = n;
                info.hasExplicitVelocity = true;
                consumed[static_cast<size_t>(idx)] = true;
                velTokenIdx = idx;
            }
        }
        else if (!info.hasExplicitVelocity && !info.hasExplicitRoundRobin && !candidateNums.empty())
        {
            if (candidateNums.size() >= 2
                && candidateNums[candidateNums.size() - 1] == candidateNums[candidateNums.size() - 2] + 1)
            {
                // Adjacent bare pair at tail: e.g. "Snare_01_02.wav" -> vel=1, rr=2
                const int vIdx = candidateNums[candidateNums.size() - 2];
                const int rIdx = candidateNums[candidateNums.size() - 1];
                int vn = 0, rn = 0;
                if (parseIntSafe(tokens[static_cast<size_t>(vIdx)].low, vn)
                    && parseIntSafe(tokens[static_cast<size_t>(rIdx)].low, rn) && rn >= 0 && rn <= 16)
                {
                    info.velocityLevel = vn;
                    info.hasExplicitVelocity = true;
                    info.roundRobin = (rn >= 1) ? (rn - 1) : 0;
                    info.hasExplicitRoundRobin = true;
                    consumed[static_cast<size_t>(vIdx)] = true;
                    consumed[static_cast<size_t>(rIdx)] = true;
                }
            }
            if (!info.hasExplicitVelocity)
            {
                const int idx = candidateNums.back();
                int n = 0;
                if (parseIntSafe(tokens[static_cast<size_t>(idx)].low, n))
                {
                    info.velocityLevel = n;
                    info.hasExplicitVelocity = true;
                    consumed[static_cast<size_t>(idx)] = true;
                }
            }
        }
    }

    // Reassemble unconsumed tokens for zone & instrument name extraction
    stem.clear();
    for (size_t i = 0; i < tokens.size(); ++i)
    {
        if (consumed[i])
            continue;
        if (!stem.empty())
            stem += ' ';
        stem += tokens[i].raw;
    }
    stem = trim(stem);

    // 3. Detect known articulation zones:
    struct ZoneEntry
    {
        const char *pattern;
        const char *canonical;
    };
    const ZoneEntry knownZones[] = {
        {"side stick", "sidestick"},
        {"cross stick", "sidestick"},
        {"sidestick", "sidestick"},
        {"cross", "sidestick"},
        {"rimshot", "rimshot"},
        {"rim shot", "rimshot"},
        {"rim", "rim"},
        {"ctr", "ctr"},
        {"center", "ctr"},
        {"centre", "ctr"},
        {"edge", "edge"},
        {"edg", "edge"},
        {"head", "head"},
        {"bow", "bow"},
        {"bell", "bell"},
        {"cup", "bell"},
        {"choke", "edge"},
        {"pedal", "pedal"},
        {"splash", "splash"},
        {"full op", "open"},
        {"open", "open"},
        {"closed", "closed"},
        {"tight", "closed"},
        {"clo", "closed"},
        {"half", "half"},
    };

    std::string stemLower = toLower(stem);

    for (const auto &ze : knownZones)
    {
        const std::string pat = ze.pattern;
        auto pos = stemLower.rfind(pat);
        if (pos != std::string::npos)
        {
            const bool atEnd = (pos + pat.size() == stemLower.size());
            const bool afterSep =
                (pos > 0 && (stemLower[pos - 1] == ' ' || stemLower[pos - 1] == '_' || stemLower[pos - 1] == '-'));
            const bool beforeSep = atEnd
                                   || (pos + pat.size() < stemLower.size()
                                       && (stemLower[pos + pat.size()] == ' ' || stemLower[pos + pat.size()] == '_'
                                           || stemLower[pos + pat.size()] == '-'));
            if ((pos == 0 || afterSep) && beforeSep)
            {
                info.zone = ze.canonical;
                info.hasExplicitZone = true;
                std::string rem = stem.substr(0, pos) + stem.substr(pos + pat.size());
                stem = trim(rem);
                break;
            }
        }
    }

    if (info.zone.empty())
        info.zone = "head";

    info.instrument = trim(stem);
    if (info.instrument.empty())
        info.instrument = "Piece";

    return info;
}

//==============================================================================
GlorpKitProject::GlorpKitProject()
{
    createNewBlankKit();
}

void GlorpKitProject::createNewBlankKit()
{
    title = "Untitled Kit";
    author = "GlorpDrums User";
    version = "3.0";
    license = "CC-BY-4.0";
    description = "";
    hitGlowColor = "#ff8200";
    sampleRate = 48000;
    loadedFilePath.clear();
    projectFilePath.clear();

    mics = {
        {"close", "Close Mic (Direct)", 1.0f, 0.0f, false, false, 0, "shared", ""},
        {"oh", "Overheads", 0.85f, 0.0f, true, false, 0, "shared", ""},
        {"room", "Room Stereo", 0.65f, 0.0f, true, false, 0, "shared", ""},
    };

    pieces.clear();
}

int GlorpKitProject::addPieceWithAutoLayout(const std::string &nameOrStem,
                                            const std::string &graphic,
                                            const std::vector<uint8_t> &pngBytes)
{
    const auto *d = findDefaultPieceLayout(nameOrStem);

    EditablePiece p;
    if (d != nullptr)
    {
        p.id = d->id;
        p.name = d->name;
        p.graphicId = !graphic.empty() ? graphic : d->graphic;
        p.outputBus = d->bus;
        p.chokeGroup = d->chokeGroup;
        p.normX = d->x;
        p.normY = d->y;
        p.normW = d->w;
        p.zOrder = d->z;
    }
    else
    {
        p.id = sanitizeId(nameOrStem);
        p.name = nameOrStem;
        p.graphicId = !graphic.empty() ? graphic : "snare";
        p.outputBus = 1;
        p.chokeGroup = "none";
        p.normX = -90.0f;
        p.normY = -280.0f;
        p.normW = 180.0f;
        p.zOrder = (int) pieces.size() + 1;
    }

    if (!pngBytes.empty())
    {
        p.customPngBytes = pngBytes;
        p.hasCustomLayout = true;
    }

    EditableZone z;
    if (d != nullptr)
    {
        z.note = d->defaultMidiNote;
        if (p.id == "hihat")
            z.name = "closed";
        else if (p.id == "ride")
            z.name = "bow";
        else if (p.id.find("crash") != std::string::npos)
            z.name = "edge";
        else
            z.name = "head";
    }
    else
    {
        z.note = 60 + (int) pieces.size();
        z.name = "head";
    }

    p.zones.push_back(std::move(z));
    pieces.push_back(std::move(p));
    normalizeZOrders();
    return (int) pieces.size() - 1;
}

void GlorpKitProject::createNewDefaultKit()
{
    title = "Custom Birch Studio";
    author = "GlorpDrums User";
    version = "2.0";
    license = "CC-BY-4.0";
    description = "Custom drumkit created in GlorpKit Studio";
    hitGlowColor = "#ff8200";
    sampleRate = 48000;
    loadedFilePath.clear();

    mics = {
        {"close", "Close Mic (Direct)", 1.0f},
        {"oh-left", "Overhead Left", 0.8f},
        {"oh-right", "Overhead Right", 0.8f},
        {"room", "Room Stereo", 0.6f},
        {"amb-left", "Ambience Far", 0.5f},
    };

    pieces.clear();

    for (const auto &d : kDefaultPieces)
    {
        EditablePiece p;
        p.id = d.id;
        p.name = d.name;
        p.graphicId = d.graphic;
        p.outputBus = d.bus;
        p.chokeGroup = d.chokeGroup;
        p.normX = d.x;
        p.normY = d.y;
        p.normW = d.w;
        p.zOrder = d.z;
        p.visible = true;

        auto addZone = [&](const char *zName, int midiNote)
        {
            EditableZone z;
            z.name = zName;
            z.graphicId = p.graphicId;
            z.note = midiNote;

            const float powers[5] = {1.00f, 0.80f, 0.60f, 0.40f, 0.20f};
            for (int vl = 0; vl < 5; ++vl)
            {
                for (int rr = 0; rr < 3; ++rr)
                {
                    EditableHit h;
                    h.name = p.id + "_" + zName + "_v" + std::to_string(5 - vl) + "_rr" + std::to_string(rr + 1);
                    h.power = powers[vl] - (float) rr * 0.02f;
                    h.velocityLayerIndex = 4 - vl;
                    h.roundRobinIndex = rr;

                    const char *defaultMics[3] = {"close", "oh-left", "room"};
                    for (const char *mc : defaultMics)
                    {
                        EditableMicSample ms;
                        ms.mic = mc;
                        ms.fileName = h.name + "_" + mc + ".wav";
                        h.micSamples.push_back(std::move(ms));
                    }
                    z.hits.push_back(std::move(h));
                }
            }

            p.zones.push_back(std::move(z));
        };

        if (p.id == "kick")
        {
            addZone("head", 36);
        }
        else if (p.id == "snare")
        {
            addZone("head", 38);
            addZone("rimshot", 40);
            addZone("rimclick", 37);
        }
        else if (p.id == "hihat")
        {
            addZone("closed", 42);
            addZone("open", 46);
            addZone("pedal", 44);
            addZone("splash", 63);
        }
        else if (p.id == "tom1")
        {
            addZone("head", 48);
            addZone("rim", 50);
        }
        else if (p.id == "tom2")
        {
            addZone("head", 47);
            addZone("rim", 60);
        }
        else if (p.id == "ftom")
        {
            addZone("head", 43);
            addZone("rim", 58);
        }
        else if (p.id == "ride")
        {
            addZone("bow", 51);
            addZone("bell", 53);
            addZone("edge", 59);
        }
        else if (p.id == "crash1")
        {
            addZone("bow", 49);
            addZone("edge", 55);
            addZone("choke", 54);
        }
        else if (p.id == "crash2")
        {
            addZone("bow", 57);
            addZone("edge", 52);
            addZone("choke", 58);
        }

        pieces.push_back(std::move(p));
    }

    normalizeZOrders();
}

//==============================================================================
void GlorpKitProject::normalizeZOrders()
{
    std::vector<size_t> order(pieces.size());
    for (size_t i = 0; i < pieces.size(); ++i)
        order[i] = i;

    std::stable_sort(
        order.begin(), order.end(), [&](size_t a, size_t b) { return pieces[a].zOrder < pieces[b].zOrder; });

    for (size_t rank = 0; rank < order.size(); ++rank)
        pieces[order[rank]].zOrder = static_cast<int>(rank) + 1;
}

bool GlorpKitProject::movePieceZOrder(int pieceIndex, int deltaZ)
{
    if (pieceIndex < 0 || pieceIndex >= static_cast<int>(pieces.size()) || deltaZ == 0)
        return false;

    normalizeZOrders();
    const int curZ = pieces[static_cast<size_t>(pieceIndex)].zOrder;
    const int targetZ = std::clamp(curZ + deltaZ, 1, static_cast<int>(pieces.size()));
    if (targetZ == curZ)
        return false;

    for (size_t i = 0; i < pieces.size(); ++i)
    {
        if (static_cast<int>(i) == pieceIndex)
            continue;
        if (pieces[i].zOrder == targetZ)
        {
            pieces[i].zOrder = curZ;
            break;
        }
    }
    pieces[static_cast<size_t>(pieceIndex)].zOrder = targetZ;
    normalizeZOrders();
    return true;
}

bool GlorpKitProject::bringPieceToFront(int pieceIndex)
{
    if (pieceIndex < 0 || pieceIndex >= static_cast<int>(pieces.size()))
        return false;

    pieces[static_cast<size_t>(pieceIndex)].zOrder = static_cast<int>(pieces.size()) + 10;
    normalizeZOrders();
    return true;
}

bool GlorpKitProject::sendPieceToBack(int pieceIndex)
{
    if (pieceIndex < 0 || pieceIndex >= static_cast<int>(pieces.size()))
        return false;

    pieces[static_cast<size_t>(pieceIndex)].zOrder = -10;
    normalizeZOrders();
    return true;
}

//==============================================================================
void GlorpKitProject::rebuildZoneLayerGrid(EditableZone &zone, int maxRoundRobins)
{
    if (zone.hits.empty())
        return;

    maxRoundRobins = std::clamp(maxRoundRobins, 1, 16);

    bool anyExplicit = false;
    int maxV = 0, maxR = 0;
    for (const auto &h : zone.hits)
    {
        if (h.velocityLayerIndex >= 0 || h.roundRobinIndex >= 0)
        {
            anyExplicit = true;
            maxV = std::max(maxV, h.velocityLayerIndex + 1);
            maxR = std::max(maxR, h.roundRobinIndex + 1);
        }
    }

    if (anyExplicit && maxV > 0 && maxR > 0)
    {
        zone.numVelocityLayers = std::clamp(std::max(zone.numVelocityLayers, maxV), 1, 32);
        zone.numRoundRobins = std::clamp(std::max(maxRoundRobins, maxR), 1, 16);
        for (auto &h : zone.hits)
        {
            if (h.velocityLayerIndex < 0)
                h.velocityLayerIndex = 0;
            if (h.roundRobinIndex < 0)
                h.roundRobinIndex = 0;
        }
        return;
    }

    // Sort hits ascending by power: softest (PP) to loudest (FF)
    std::stable_sort(zone.hits.begin(),
                     zone.hits.end(),
                     [](const EditableHit &a, const EditableHit &b) { return a.power < b.power; });

    const int totalHits = static_cast<int>(zone.hits.size());
    const int neededLayers =
        std::max(zone.numVelocityLayers,
                 static_cast<int>(std::ceil(static_cast<float>(totalHits) / static_cast<float>(maxRoundRobins))));
    zone.numVelocityLayers = std::clamp(neededLayers, 1, 32);
    zone.numRoundRobins = maxRoundRobins;

    for (size_t i = 0; i < zone.hits.size(); ++i)
    {
        zone.hits[i].velocityLayerIndex =
            std::clamp(static_cast<int>(i) / maxRoundRobins, 0, zone.numVelocityLayers - 1);
        zone.hits[i].roundRobinIndex = std::clamp(static_cast<int>(i) % maxRoundRobins, 0, zone.numRoundRobins - 1);
    }
}

void GlorpKitProject::autoComputeZonePowers(int pieceIndex, int zoneIndex)
{
    if (pieceIndex < 0 || pieceIndex >= static_cast<int>(pieces.size()))
        return;
    auto &piece = pieces[static_cast<size_t>(pieceIndex)];
    if (zoneIndex < 0 || zoneIndex >= static_cast<int>(piece.zones.size()))
        return;
    auto &zone = piece.zones[static_cast<size_t>(zoneIndex)];
    if (zone.hits.empty())
        return;

    SampleCache cache;
    std::vector<float> energies(zone.hits.size(), 0.0f);
    float maxEnergy = 0.0f;

    for (size_t h = 0; h < zone.hits.size(); ++h)
    {
        const auto &hit = zone.hits[h];
        if (hit.micSamples.empty())
            continue;

        const EditableMicSample *chosen = &hit.micSamples.front();
        for (const auto &ms : hit.micSamples)
            if (ms.mic == "close")
            {
                chosen = &ms;
                break;
            }

        std::string sampleUri;
        if (!chosen->sourceDiskPath.empty())
            sampleUri = chosen->sourceDiskPath;
        else if (!chosen->sourceArchivePath.empty() && chosen->archiveOffset >= 0)
            sampleUri = "glorpkit://" + chosen->sourceArchivePath + "#" + std::to_string(chosen->archiveOffset) + ":"
                        + std::to_string(chosen->archiveLength);

        if (!sampleUri.empty())
        {
            auto handle = cache.open(sampleUri);
            if (handle.valid && handle.numFrames > 0)
            {
                const int64_t framesToCheck = std::min<int64_t>(handle.numFrames, 24000);
                std::vector<float> buf(static_cast<size_t>(framesToCheck), 0.0f);
                handle.read(0, framesToCheck, chosen->fileChannel, buf.data());

                double sumSq = 0.0;
                float peak = 0.0f;
                for (float s : buf)
                {
                    sumSq += static_cast<double>(s * s);
                    peak = std::max(peak, std::abs(s));
                }
                const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(framesToCheck)));
                energies[h] = 0.65f * peak + 0.35f * rms;
                maxEnergy = std::max(maxEnergy, energies[h]);
            }
        }
    }

    std::set<int> distinctVelLayers;
    for (const auto &h : zone.hits)
        distinctVelLayers.insert(h.velocityLayerIndex);

    if (distinctVelLayers.size() > 1)
    {
        // Hits already have assigned velocity tiers (from filename parsing or manual matrix layout).
        // Recalibrate power proportionally to their velocity layer to preserve user layout:
        const int numVL = std::max(1, zone.numVelocityLayers);
        for (auto &h : zone.hits)
        {
            const float t =
                (numVL > 1) ? static_cast<float>(h.velocityLayerIndex) / static_cast<float>(numVL - 1) : 1.0f;
            h.power = 0.12f + 0.88f * t;
        }
    }
    else
    {
        // Untiered hits: sort by measured acoustic energy
        if (maxEnergy > 1e-6f)
        {
            for (size_t h = 0; h < zone.hits.size(); ++h)
            {
                if (energies[h] > 0.0f)
                    zone.hits[h].power = std::clamp(energies[h] / maxEnergy, 0.08f, 1.0f);
            }
        }
        else
        {
            const size_t N = zone.hits.size();
            for (size_t h = 0; h < N; ++h)
            {
                const float t = (N > 1) ? static_cast<float>(h) / static_cast<float>(N - 1) : 0.0f;
                zone.hits[h].power = 0.12f + t * 0.88f;
            }
        }

        rebuildZoneLayerGrid(zone, zone.numRoundRobins);
    }
}

int GlorpKitProject::importAudioFilesIntoZone(int pieceIndex,
                                              int zoneIndex,
                                              const std::vector<std::string> &filePaths,
                                              const std::string &targetMic)
{
    if (pieceIndex < 0 || pieceIndex >= static_cast<int>(pieces.size()))
        return 0;
    auto &piece = pieces[static_cast<size_t>(pieceIndex)];
    if (zoneIndex < 0 || zoneIndex >= static_cast<int>(piece.zones.size()))
        return 0;
    auto &zone = piece.zones[static_cast<size_t>(zoneIndex)];

    const std::string micId = targetMic.empty() ? "close" : targetMic;

    struct ProbedFile
    {
        ParsedSampleInfo info;
        WavHeaderInfo wav;
    };

    std::vector<ProbedFile> parsedList;
    int maxVel = 1;
    int maxRr = 0;
    bool anyExplicitVel = false;
    bool anyExplicitRr = false;
    bool anyStereoFile = false;

    for (const auto &p : filePaths)
    {
        std::error_code ec;
        if (!fs::is_regular_file(p, ec))
            continue;
        ProbedFile pf;
        pf.info = parseSampleFilename(p);
        pf.wav = probeWavHeader(p);
        if (pf.wav.valid && pf.wav.numChannels >= 2)
            anyStereoFile = true;
        if (pf.info.hasExplicitVelocity)
        {
            anyExplicitVel = true;
            maxVel = std::max(maxVel, pf.info.velocityLevel);
        }
        if (pf.info.hasExplicitRoundRobin)
        {
            anyExplicitRr = true;
            maxRr = std::max(maxRr, pf.info.roundRobin);
        }
        parsedList.push_back(std::move(pf));
    }

    if (parsedList.empty())
        return 0;

    // Sort deterministically with natural numeric order so multi-mic imports align 1:1
    std::stable_sort(parsedList.begin(),
                     parsedList.end(),
                     [](const ProbedFile &a, const ProbedFile &b)
                     { return naturalLessStr(a.info.fileName, b.info.fileName); });

    // Ensure target mic exists; auto-mark stereo when importing stereo WAVs into an empty/new mic
    const bool hadSamplesBefore = (countSamplesUsingMic(micId) > 0);
    const int micIdx = findOrCreateMic(micId, micId, "shared", "", anyStereoFile);
    if (micIdx >= 0 && anyStereoFile && !hadSamplesBefore)
        mics[static_cast<size_t>(micIdx)].stereo = true;

    // If the zone contains only placeholder dummy hits with no real audio on disk/archive, clear them.
    bool onlyPlaceholders = true;
    for (const auto &h : zone.hits)
    {
        for (const auto &ms : h.micSamples)
        {
            if (!ms.sourceDiskPath.empty() || (!ms.sourceArchivePath.empty() && ms.archiveOffset >= 0))
            {
                onlyPlaceholders = false;
                break;
            }
        }
        if (!onlyPlaceholders)
            break;
    }
    if (onlyPlaceholders)
        zone.hits.clear();

    const bool zoneWasEmpty = zone.hits.empty();

    // Compact distinct velocity values when non-contiguous (e.g. MIDI 20/60/127 or 0-based 0..7)
    std::map<int, int> velToRow;
    if (anyExplicitVel)
    {
        std::set<int> uniqVels;
        for (const auto &pf : parsedList)
            if (pf.info.hasExplicitVelocity)
                uniqVels.insert(pf.info.velocityLevel);

        const bool useDirect1Based = (!uniqVels.empty() && *uniqVels.begin() >= 1 && *uniqVels.rbegin() <= 32);
        if (useDirect1Based)
        {
            for (int v : uniqVels)
                velToRow[v] = v - 1;
            zone.numVelocityLayers = std::clamp(std::max(zone.numVelocityLayers, *uniqVels.rbegin()), 1, 32);
        }
        else
        {
            std::vector<int> sorted(uniqVels.begin(), uniqVels.end());
            const int rows = std::clamp(static_cast<int>(sorted.size()), 1, 32);
            for (size_t i = 0; i < sorted.size(); ++i)
            {
                const int row =
                    (sorted.size() <= 32)
                        ? static_cast<int>(i)
                        : std::clamp(static_cast<int>((i * 31) / std::max<size_t>(1, sorted.size() - 1)), 0, 31);
                velToRow[sorted[i]] = row;
            }
            zone.numVelocityLayers = std::clamp(std::max(zone.numVelocityLayers, rows), 1, 32);
        }
        if (anyExplicitRr)
            zone.numRoundRobins = std::clamp(std::max(zone.numRoundRobins, maxRr + 1), 1, 16);
    }
    else if (anyExplicitRr)
    {
        zone.numRoundRobins = std::clamp(std::max(zone.numRoundRobins, maxRr + 1), 1, 16);
        if (zoneWasEmpty)
        {
            const int neededRows = static_cast<int>(std::ceil(static_cast<float>(parsedList.size())
                                                              / static_cast<float>(std::max(1, zone.numRoundRobins))));
            zone.numVelocityLayers = std::clamp(std::max(zone.numVelocityLayers, neededRows), 1, 32);
        }
    }
    else if (zoneWasEmpty)
    {
        const int neededRows = static_cast<int>(
            std::ceil(static_cast<float>(parsedList.size()) / static_cast<float>(std::max(1, zone.numRoundRobins))));
        if (neededRows > zone.numVelocityLayers)
            zone.numVelocityLayers = std::clamp(neededRows, 1, 32);
    }

    // Build lookup of existing hits by (velLayer, rr) so additional mics merge onto matching hits!
    auto findHitAtCell = [&](int velIdx, int rrIdx) -> EditableHit *
    {
        for (auto &h : zone.hits)
            if (h.velocityLayerIndex == velIdx && h.roundRobinIndex == rrIdx)
                return &h;
        return nullptr;
    };

    // Track cells filled during THIS import batch so multiple round robins at the same velocity
    // never overwrite each other even if their RR suffix wasn't explicitly recognized!
    std::set<std::pair<int, int>> claimedInBatch;
    std::map<int, int> nextRowForRr;

    int added = 0;
    for (size_t idx = 0; idx < parsedList.size(); ++idx)
    {
        const auto &pf = parsedList[idx];
        const auto &info = pf.info;

        int targetVel = 0;
        int targetRr = 0;
        float targetPower = 1.0f;

        if (anyExplicitVel && info.hasExplicitVelocity)
        {
            auto itV = velToRow.find(info.velocityLevel);
            targetVel = std::clamp(
                itV != velToRow.end() ? itV->second : (info.velocityLevel - 1), 0, zone.numVelocityLayers - 1);
            targetRr = info.hasExplicitRoundRobin ? std::clamp(info.roundRobin, 0, 15) : 0;
            while (claimedInBatch.count({targetVel, targetRr}) > 0 && targetRr < 15)
                ++targetRr;
            if (targetRr + 1 > zone.numRoundRobins)
                zone.numRoundRobins = std::clamp(targetRr + 1, 1, 16);
            const float t = (zone.numVelocityLayers > 1)
                                ? static_cast<float>(targetVel) / static_cast<float>(zone.numVelocityLayers - 1)
                                : 1.0f;
            targetPower = 0.12f + 0.88f * t;
        }
        else if (anyExplicitRr && info.hasExplicitRoundRobin)
        {
            targetRr = std::clamp(info.roundRobin, 0, 15);
            targetVel = std::clamp(nextRowForRr[targetRr]++, 0, 31);
            if (targetRr + 1 > zone.numRoundRobins)
                zone.numRoundRobins = std::clamp(targetRr + 1, 1, 16);
            if (targetVel + 1 > zone.numVelocityLayers)
                zone.numVelocityLayers = std::clamp(targetVel + 1, 1, 32);
            const float t = (zone.numVelocityLayers > 1)
                                ? static_cast<float>(targetVel) / static_cast<float>(zone.numVelocityLayers - 1)
                                : 1.0f;
            targetPower = 0.12f + 0.88f * t;
        }
        else if (!zoneWasEmpty && idx < zone.hits.size())
        {
            // Align untiered secondary mic imports 1:1 with existing hits in order
            targetVel = zone.hits[idx].velocityLayerIndex;
            targetRr = zone.hits[idx].roundRobinIndex;
            targetPower = zone.hits[idx].power;
        }
        else
        {
            const int rrCols = std::max(1, zone.numRoundRobins);
            targetVel = std::clamp(static_cast<int>(idx) / rrCols, 0, std::max(0, zone.numVelocityLayers - 1));
            targetRr = std::clamp(static_cast<int>(idx) % rrCols, 0, rrCols - 1);
            const float t = (zone.numVelocityLayers > 1)
                                ? static_cast<float>(targetVel) / static_cast<float>(zone.numVelocityLayers - 1)
                                : 1.0f;
            targetPower = 0.12f + 0.88f * t;
        }

        claimedInBatch.insert({targetVel, targetRr});

        EditableMicSample ms;
        ms.mic = micId;
        ms.fileName = fs::path(info.rawPath).filename().string();
        ms.sourceDiskPath = info.rawPath;
        ms.fileChannel = 0;
        ms.wavChannels = pf.wav.valid ? pf.wav.numChannels : 1;

        if (auto *existing = findHitAtCell(targetVel, targetRr))
        {
            // Merge into existing multi-mic hit at this (Vel, RR) cell!
            if (auto *existingMic = existing->findMicSample(micId))
                *existingMic = std::move(ms);
            else
                existing->micSamples.push_back(std::move(ms));
        }
        else
        {
            EditableHit hit;
            hit.name = fs::path(info.rawPath).stem().string();
            hit.velocityLayerIndex = targetVel;
            hit.roundRobinIndex = targetRr;
            hit.power = targetPower;
            hit.micSamples.push_back(std::move(ms));
            zone.hits.push_back(std::move(hit));
        }
        ++added;
    }

    if (!anyExplicitVel && zoneWasEmpty)
    {
        autoComputeZonePowers(pieceIndex, zoneIndex);
    }

    return added;
}

bool GlorpKitProject::moveSampleToCell(
    int pieceIndex, int zoneIndex, int hitIndex, int newVelocityLayer, int newRoundRobin)
{
    if (pieceIndex < 0 || pieceIndex >= static_cast<int>(pieces.size()))
        return false;
    auto &piece = pieces[static_cast<size_t>(pieceIndex)];
    if (zoneIndex < 0 || zoneIndex >= static_cast<int>(piece.zones.size()))
        return false;
    auto &zone = piece.zones[static_cast<size_t>(zoneIndex)];
    if (hitIndex < 0 || hitIndex >= static_cast<int>(zone.hits.size()))
        return false;

    newVelocityLayer = std::clamp(newVelocityLayer, 0, std::max(0, zone.numVelocityLayers - 1));
    newRoundRobin = std::clamp(newRoundRobin, 0, std::max(0, zone.numRoundRobins - 1));

    zone.hits[static_cast<size_t>(hitIndex)].velocityLayerIndex = newVelocityLayer;
    zone.hits[static_cast<size_t>(hitIndex)].roundRobinIndex = newRoundRobin;

    const int numVL = std::max(1, zone.numVelocityLayers);
    const float t = (numVL > 1) ? static_cast<float>(newVelocityLayer) / static_cast<float>(numVL - 1) : 1.0f;
    zone.hits[static_cast<size_t>(hitIndex)].power = 0.12f + 0.88f * t;
    return true;
}

bool GlorpKitProject::swapSampleCells(int pieceIndex, int zoneIndex, int hitAIndex, int hitBIndex)
{
    if (pieceIndex < 0 || pieceIndex >= static_cast<int>(pieces.size()))
        return false;
    auto &piece = pieces[static_cast<size_t>(pieceIndex)];
    if (zoneIndex < 0 || zoneIndex >= static_cast<int>(piece.zones.size()))
        return false;
    auto &zone = piece.zones[static_cast<size_t>(zoneIndex)];
    if (hitAIndex < 0 || hitAIndex >= static_cast<int>(zone.hits.size()))
        return false;
    if (hitBIndex < 0 || hitBIndex >= static_cast<int>(zone.hits.size()))
        return false;

    std::swap(zone.hits[static_cast<size_t>(hitAIndex)].velocityLayerIndex,
              zone.hits[static_cast<size_t>(hitBIndex)].velocityLayerIndex);
    std::swap(zone.hits[static_cast<size_t>(hitAIndex)].roundRobinIndex,
              zone.hits[static_cast<size_t>(hitBIndex)].roundRobinIndex);
    std::swap(zone.hits[static_cast<size_t>(hitAIndex)].power, zone.hits[static_cast<size_t>(hitBIndex)].power);
    return true;
}

void GlorpKitProject::setZoneGridDimensions(int pieceIndex, int zoneIndex, int numVelLayers, int numRoundRobins)
{
    if (pieceIndex < 0 || pieceIndex >= static_cast<int>(pieces.size()))
        return;
    auto &piece = pieces[static_cast<size_t>(pieceIndex)];
    if (zoneIndex < 0 || zoneIndex >= static_cast<int>(piece.zones.size()))
        return;
    auto &zone = piece.zones[static_cast<size_t>(zoneIndex)];

    zone.numVelocityLayers = std::clamp(numVelLayers, 1, 32);
    zone.numRoundRobins = std::clamp(numRoundRobins, 1, 16);

    for (auto &h : zone.hits)
    {
        h.velocityLayerIndex = std::clamp(h.velocityLayerIndex, 0, zone.numVelocityLayers - 1);
        h.roundRobinIndex = std::clamp(h.roundRobinIndex, 0, zone.numRoundRobins - 1);
    }
}

//==============================================================================
bool GlorpKitProject::openGlorpKitArchive(const std::string &archivePath, std::string &outError)
{
    GlorpKitReader reader;
    if (!reader.open(archivePath))
    {
        outError = "Could not open .glorpkit archive: " + archivePath;
        return false;
    }

    if (!reader.isNativeGlorpKit())
    {
        // Legacy DrumGizmo-in-ZIP archive: load via DrumKit::load and convert
        return importDrumGizmoXml(archivePath, outError);
    }

    GlorpKitManifest manifest;
    std::vector<GlorpGraphic> graphics;
    if (!reader.readNativeKitManifest(manifest, graphics))
    {
        outError = "Failed to parse kit.xml in " + archivePath;
        return false;
    }

    std::vector<GlorpInstrumentSpec> instSpecs;
    if (!reader.readNativeInstruments(instSpecs))
    {
        outError = "No valid instruments found in " + archivePath;
        return false;
    }

    title = manifest.title.empty() ? fs::path(archivePath).stem().string() : manifest.title;
    author = manifest.author.empty() ? "Unknown" : manifest.author;
    version = manifest.version.empty() ? "2.0" : manifest.version;
    license = manifest.license.empty() ? "Custom" : manifest.license;
    description = manifest.description;
    hitGlowColor = manifest.hitGlowColor.empty() ? "#ff8200" : manifest.hitGlowColor;
    sampleRate = manifest.declaredSampleRate;
    loadedFilePath = archivePath;

    mics = manifest.mics;
    if (mics.empty())
        mics.push_back({"close", "Close Mic (Direct)", 1.0f});

    std::map<std::string, std::string> graphicSrcMap;
    for (const auto &g : graphics)
        graphicSrcMap[g.name] = g.src;

    pieces.clear();
    int fallbackZ = 1;

    for (const auto &spec : instSpecs)
    {
        EditablePiece p;
        p.name = spec.name;
        p.id = spec.id;
        p.graphicId = spec.graphic.empty() ? spec.id : spec.graphic;
        p.outputBus = spec.outputBus;
        p.chokeGroup = spec.chokeGroup;

        if (spec.hasCustomLayout)
        {
            p.normX = spec.normX;
            p.normY = spec.normY;
            p.normW = spec.normW;
            p.zOrder = spec.zOrder > 0 ? spec.zOrder : fallbackZ++;
        }
        else if (const auto *def = findDefaultPieceLayout(spec.id.empty() ? spec.name : spec.id))
        {
            p.normX = def->x;
            p.normY = def->y;
            p.normW = def->w;
            p.zOrder = def->z;
        }
        else
        {
            p.normX = -100.0f + static_cast<float>(fallbackZ * 30);
            p.normY = -350.0f;
            p.normW = 160.0f;
            p.zOrder = fallbackZ++;
        }

        // Load custom PNG bytes if embedded in the archive
        std::string pngArcPath;
        auto git = graphicSrcMap.find(p.graphicId);
        if (git != graphicSrcMap.end() && git->second.rfind("builtin:", 0) != 0)
            pngArcPath = git->second;
        else if (!p.graphicId.empty() && p.graphicId.rfind("builtin:", 0) != 0)
            pngArcPath = "assets/" + p.graphicId + ".png";

        if (!pngArcPath.empty() && reader.hasEntry(pngArcPath))
        {
            if (reader.readEntryBytes(pngArcPath, p.customPngBytes))
                p.customPngFileName = fs::path(pngArcPath).filename().string();
        }

        for (const auto &zspec : spec.zones)
        {
            EditableZone z;
            z.name = zspec.name;
            z.graphicId = zspec.graphic.empty() ? p.graphicId : zspec.graphic;
            z.note = zspec.note;
            z.altNote = zspec.altNote;
            if (!zspec.notes.empty())
                z.setNotesList(zspec.notes);
            z.chokes = zspec.chokes;

            // Group GlorpSampleRef entries into EditableHit by hit name
            std::map<std::string, size_t> hitIdxMap;
            for (const auto &sref : zspec.samples)
            {
                const std::string hitKey = !sref.name.empty() ? sref.name : fs::path(sref.file).stem().string();
                auto it = hitIdxMap.find(hitKey);
                if (it == hitIdxMap.end())
                {
                    hitIdxMap[hitKey] = z.hits.size();
                    EditableHit hit;
                    hit.name = hitKey;
                    hit.power = sref.power;
                    if (sref.velocityLayer >= 1)
                        hit.velocityLayerIndex = sref.velocityLayer - 1;
                    if (sref.roundRobin >= 1)
                        hit.roundRobinIndex = sref.roundRobin - 1;

                    EditableMicSample ms;
                    ms.mic = sref.mic;
                    ms.fileName = fs::path(sref.file).filename().string();
                    ms.sourceArchivePath = archivePath;
                    ms.archiveOffset = sref.archiveOffset;
                    ms.archiveLength = sref.archiveLength;
                    ms.fileChannel = sref.fileChannel;

                    hit.micSamples.push_back(std::move(ms));
                    z.hits.push_back(std::move(hit));
                }
                else
                {
                    EditableMicSample ms;
                    ms.mic = sref.mic;
                    ms.fileName = fs::path(sref.file).filename().string();
                    ms.sourceArchivePath = archivePath;
                    ms.archiveOffset = sref.archiveOffset;
                    ms.archiveLength = sref.archiveLength;
                    ms.fileChannel = sref.fileChannel;
                    z.hits[it->second].micSamples.push_back(std::move(ms));
                }
            }

            // Detect velocity layers and round robins from sample names if not explicitly tagged
            int maxDetectedVel = 0;
            int maxDetectedRr = 0;
            bool anyExplicitVelOrRr = false;

            for (auto &h : z.hits)
            {
                if (h.velocityLayerIndex < 0 || h.roundRobinIndex < 0)
                {
                    auto parsed = parseSampleFilename(h.name);
                    if (parsed.hasExplicitVelocity && parsed.velocityLevel >= 1 && h.velocityLayerIndex < 0)
                        h.velocityLayerIndex = parsed.velocityLevel - 1;
                    if (parsed.hasExplicitRoundRobin && parsed.roundRobin >= 0 && h.roundRobinIndex < 0)
                        h.roundRobinIndex = parsed.roundRobin;
                }
                if (h.velocityLayerIndex >= 0)
                {
                    maxDetectedVel = std::max(maxDetectedVel, h.velocityLayerIndex + 1);
                    anyExplicitVelOrRr = true;
                }
                if (h.roundRobinIndex >= 0)
                {
                    maxDetectedRr = std::max(maxDetectedRr, h.roundRobinIndex + 1);
                    anyExplicitVelOrRr = true;
                }
            }

            if (anyExplicitVelOrRr)
            {
                z.numVelocityLayers = std::clamp(std::max({zspec.velocityLayers, maxDetectedVel, 1}), 1, 32);
                z.numRoundRobins = std::clamp(std::max({zspec.roundRobin, maxDetectedRr, 1}), 1, 16);

                for (auto &h : z.hits)
                {
                    if (h.velocityLayerIndex < 0)
                        h.velocityLayerIndex = 0;
                    if (h.roundRobinIndex < 0)
                        h.roundRobinIndex = 0;
                }
            }
            else
            {
                rebuildZoneLayerGrid(z, std::max(1, zspec.roundRobin));
            }

            p.zones.push_back(std::move(z));
        }

        pieces.push_back(std::move(p));
    }

    normalizeZOrders();
    return true;
}

//==============================================================================
bool GlorpKitProject::importDrumGizmoXml(const std::string &drumkitXmlPath, std::string &outError)
{
    DrumKit dk = DrumKit::load(drumkitXmlPath);
    if (!dk.error.empty() || dk.instruments.empty())
    {
        outError = dk.error.empty() ? "No valid instruments in DrumGizmo kit" : dk.error;
        return false;
    }

    title = dk.displayName();
    author = dk.author.empty() ? "DrumGizmo Kit" : dk.author;
    version = "2.0";
    license = dk.license.empty() ? "Custom" : dk.license;
    description = dk.description;
    hitGlowColor = dk.hitGlowColor.empty() ? "#ff8200" : dk.hitGlowColor;
    sampleRate = dk.declaredSampleRate;
    loadedFilePath = drumkitXmlPath;

    mics.clear();
    for (const auto &ch : dk.channels)
        mics.push_back({ch.name, ch.title.empty() ? ch.name : ch.title, 1.0f});
    if (mics.empty())
        mics.push_back({"close", "Close Mic", 1.0f});

    pieces.clear();
    std::map<std::string, size_t> pieceMap;

    for (const auto &inst : dk.instruments)
    {
        const std::string pName = inst.logicalName.empty() ? inst.displayName : inst.logicalName;
        const std::string pId = sanitizeId(pName);

        size_t pIdx = 0;
        auto it = pieceMap.find(pId);
        if (it == pieceMap.end())
        {
            pIdx = pieces.size();
            pieceMap[pId] = pIdx;

            EditablePiece ep;
            ep.name = pName;
            ep.id = pId;
            ep.graphicId = pId;
            ep.outputBus = inst.outputBus;
            ep.chokeGroup = inst.group.empty() ? "none" : inst.group;

            if (const auto *def = findDefaultPieceLayout(pId))
            {
                ep.graphicId = def->graphic;
                ep.normX = def->x;
                ep.normY = def->y;
                ep.normW = def->w;
                ep.zOrder = def->z;
            }
            else
            {
                ep.normX = -150.0f + static_cast<float>(pIdx * 35);
                ep.normY = -340.0f;
                ep.normW = 165.0f;
                ep.zOrder = static_cast<int>(pIdx) + 1;
            }
            pieces.push_back(std::move(ep));
        }
        else
        {
            pIdx = it->second;
        }

        EditableZone ez;
        ez.name = inst.zoneName.empty() ? "head" : inst.zoneName;
        ez.graphicId = pieces[pIdx].graphicId;
        ez.note = 36;
        for (const auto &[noteNum, mappedName] : dk.suggestedMap)
        {
            if (mappedName == inst.name || mappedName == inst.displayName)
            {
                ez.note = noteNum;
                break;
            }
        }

        for (const auto &sh : inst.samples)
        {
            EditableHit eh;
            eh.name = sh.name;
            eh.power = sh.power;

            for (const auto &af : sh.audioFiles)
            {
                EditableMicSample ms;
                ms.mic = af.channel;
                ms.fileName = fs::path(af.file).filename().string();
                ms.fileChannel = af.fileChannel;
                if (af.archiveOffset >= 0 && !inst.archivePath.empty())
                {
                    ms.sourceArchivePath = inst.archivePath;
                    ms.archiveOffset = af.archiveOffset;
                    ms.archiveLength = af.archiveLength;
                }
                else
                {
                    ms.sourceDiskPath = inst.samplePath(af);
                }
                eh.micSamples.push_back(std::move(ms));
            }
            if (!eh.micSamples.empty())
                ez.hits.push_back(std::move(eh));
        }

        rebuildZoneLayerGrid(ez, 3);
        pieces[pIdx].zones.push_back(std::move(ez));
    }

    normalizeZOrders();
    return true;
}

//==============================================================================
bool GlorpKitProject::exportToGlorpKit(const std::string &outputArchivePath,
                                       std::string &outError,
                                       std::function<void(const ExportProgress &)> onProgress,
                                       const std::atomic<bool> *cancelFlag) const
{
    // If exporting over the same archive file that is currently open as a slice source,
    // write to a temporary sibling file first and atomically rename on completion.
    const fs::path targetPath = fs::absolute(outputArchivePath);
    const fs::path tempPath = targetPath.parent_path() / (targetPath.filename().string() + ".tmp_build");

    // Pre-calculate total audio files and estimated bytes for progress reporting
    ExportProgress prog;
    {
        std::error_code ec;
        for (const auto &p : pieces)
        {
            for (const auto &z : p.zones)
            {
                std::set<std::string> seenInZone;
                for (const auto &hit : z.hits)
                {
                    for (const auto &ms : hit.micSamples)
                    {
                        const std::string micDir = sanitizeId(ms.mic.empty() ? "close" : ms.mic);
                        const std::string wavName = ms.fileName.empty() ? (hit.name + ".wav") : ms.fileName;
                        const std::string key = micDir + "/" + wavName;
                        if (seenInZone.insert(key).second)
                        {
                            prog.totalFiles++;
                            if (!ms.sourceDiskPath.empty() && fs::exists(ms.sourceDiskPath, ec))
                                prog.estimatedTotalBytes += static_cast<int64_t>(fs::file_size(ms.sourceDiskPath, ec));
                            else if (ms.archiveLength > 0)
                                prog.estimatedTotalBytes += ms.archiveLength;
                        }
                    }
                }
            }
        }
    }

    auto checkCancelled = [&]() -> bool
    {
        if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
        {
            outError = "Export cancelled by user";
            return true;
        }
        return false;
    };

    GlorpKitWriter writer;
    if (!writer.open(tempPath.string()))
    {
        outError = "Could not open output file for writing: " + tempPath.string();
        return false;
    }

    // 1. Build kit.xml (version="3.0" — backward compatible with v2.0 readers)
    {
        std::string effectiveTitle = title;
        if (effectiveTitle.empty() || effectiveTitle == "Untitled Kit")
        {
            const auto stem = targetPath.stem().string();
            if (!stem.empty() && stem != "Untitled Kit" && stem != "Untitled_Kit")
                effectiveTitle = stem;
        }

        std::ostringstream ss;
        ss << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
        ss << "<glorpkit version=\"3.0\" name=\"" << escapeXml(effectiveTitle) << "\" " << "author=\""
           << escapeXml(author) << "\" " << "license=\"" << escapeXml(license) << "\" " << "samplerate=\"" << sampleRate
           << "\" " << "hit-glow-color=\"" << escapeXml(hitGlowColor) << "\">\n";

        if (!description.empty())
            ss << "  <description>" << escapeXml(description) << "</description>\n";

        ss << "  <mics>\n";
        for (const auto &m : mics)
        {
            ss << "    <mic name=\"" << escapeXml(m.name) << "\" " << "title=\""
               << escapeXml(m.title.empty() ? m.name : m.title) << "\" " << "default=\"" << std::fixed
               << std::setprecision(2) << m.defaultLevel << "\" " << "pan=\"" << std::fixed << std::setprecision(2)
               << m.defaultPan << "\" " << "stereo=\"" << (m.stereo ? "true" : "false") << "\" " << "phase-invert=\""
               << (m.defaultPhaseInvert ? "true" : "false") << "\" " << "output-bus=\"" << m.defaultOutputBus << "\" "
               << "scope=\"" << escapeXml(m.scope.empty() ? "shared" : m.scope) << "\"";
            if (!m.ownerPieceId.empty())
                ss << " owner=\"" << escapeXml(m.ownerPieceId) << "\"";
            ss << "/>\n";
        }
        ss << "  </mics>\n";

        auto getExportPieceGraphicName = [](const EditablePiece &p, size_t idx) -> std::string
        {
            if (!p.customPngBytes.empty())
            {
                std::string pId = sanitizeId(p.id.empty() ? p.name : p.id);
                if (pId.empty() || pId == "piece")
                    pId = "piece_" + std::to_string(idx + 1);
                return pId;
            }
            return !p.graphicId.empty() ? p.graphicId : "snare";
        };

        ss << "  <graphics>\n";
        std::set<std::string> writtenGraphics;
        for (size_t i = 0; i < pieces.size(); ++i)
        {
            const auto &p = pieces[i];
            const std::string gName = getExportPieceGraphicName(p, i);
            if (writtenGraphics.insert(gName).second)
            {
                const std::string srcAttr =
                    !p.customPngBytes.empty() ? ("assets/" + gName + ".png") : ("builtin:" + gName);
                ss << "    <graphic name=\"" << escapeXml(gName) << "\" src=\"" << escapeXml(srcAttr) << "\"/>\n";
            }
        }
        ss << "  </graphics>\n";
        ss << "</glorpkit>\n";

        if (!writer.addMemoryString("kit.xml", ss.str()))
        {
            outError = "Failed to write kit.xml";
            return false;
        }
    }

    // 2. Write embedded custom PNG graphics (assets/*.png)
    {
        auto getExportPieceGraphicName = [](const EditablePiece &p, size_t idx) -> std::string
        {
            if (!p.customPngBytes.empty())
            {
                std::string pId = sanitizeId(p.id.empty() ? p.name : p.id);
                if (pId.empty() || pId == "piece")
                    pId = "piece_" + std::to_string(idx + 1);
                return pId;
            }
            return !p.graphicId.empty() ? p.graphicId : "snare";
        };

        std::set<std::string> writtenPngs;
        for (size_t i = 0; i < pieces.size(); ++i)
        {
            const auto &p = pieces[i];
            if (!p.customPngBytes.empty())
            {
                const std::string gName = getExportPieceGraphicName(p, i);
                const std::string arcPng = "assets/" + gName + ".png";
                if (writtenPngs.insert(arcPng).second)
                {
                    if (!writer.addMemoryBytes(arcPng, p.customPngBytes.data(), p.customPngBytes.size()))
                    {
                        outError = "Failed to embed custom PNG asset: " + arcPng;
                        return false;
                    }
                }
            }
        }
    }

    // 3. Write presets/factory-mixer.xml
    {
        std::ostringstream ms;
        ms << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<glorp-mixer>\n";
        for (const auto &m : mics)
            ms << "  <mic name=\"" << escapeXml(m.name) << "\" level=\"" << std::fixed << std::setprecision(2)
               << m.defaultLevel << "\"/>\n";

        for (const auto &p : pieces)
            for (const auto &z : p.zones)
                ms << "  <instrument name=\"" << escapeXml(p.name) << "\" zone=\"" << escapeXml(z.name)
                   << "\" level=\"1.0\" pan=\"0.0\"/>\n";

        ms << "</glorp-mixer>\n";
        writer.addMemoryString("presets/factory-mixer.xml", ms.str());
    }

    // 4. Write instruments/<id>/instrument.xml, <zone>/zone.xml, and samples/<mic>/*.wav
    auto getExportPieceGraphicName = [](const EditablePiece &p, size_t idx) -> std::string
    {
        if (!p.customPngBytes.empty())
        {
            std::string pId = sanitizeId(p.id.empty() ? p.name : p.id);
            if (pId.empty() || pId == "piece")
                pId = "piece_" + std::to_string(idx + 1);
            return pId;
        }
        return !p.graphicId.empty() ? p.graphicId : "snare";
    };

    std::set<std::string> usedInstDirs;
    for (size_t i = 0; i < pieces.size(); ++i)
    {
        if (checkCancelled())
        {
            std::error_code rmEc;
            fs::remove(tempPath, rmEc);
            return false;
        }

        const auto &p = pieces[i];
        std::string pId = sanitizeId(p.id.empty() ? p.name : p.id);
        if (pId.empty() || pId == "piece")
            pId = "piece_" + std::to_string(i + 1);
        if (usedInstDirs.count(pId) > 0)
            pId += "_" + std::to_string(i + 1);
        usedInstDirs.insert(pId);

        const std::string gName = getExportPieceGraphicName(p, i);

        std::ostringstream is;
        is << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
        is << "<glorp-instrument name=\"" << escapeXml(p.name) << "\" " << "graphic=\"" << escapeXml(gName) << "\" "
           << "output-bus=\"" << p.outputBus << "\" " << "choke-group=\"" << escapeXml(p.chokeGroup) << "\" "
           << std::fixed << std::setprecision(4) << "norm-x=\"" << p.normX << "\" " << "norm-y=\"" << p.normY << "\" "
           << "norm-w=\"" << p.normW << "\" " << "z-order=\"" << p.zOrder << "\">\n";

        for (const auto &z : p.zones)
        {
            is << "  <zone name=\"" << escapeXml(z.name) << "\" " << "graphic=\""
               << escapeXml(z.graphicId.empty() ? gName : z.graphicId) << "\"";
            const auto allNotes = z.getAllNotes();
            if (!allNotes.empty())
                is << " note=\"" << allNotes[0] << "\"";
            if (allNotes.size() >= 2)
                is << " alt-note=\"" << allNotes[1] << "\"";
            if (allNotes.size() > 2)
            {
                is << " notes=\"";
                for (size_t ni = 0; ni < allNotes.size(); ++ni)
                    is << (ni > 0 ? "," : "") << allNotes[ni];
                is << "\"";
            }
            is << "/>\n";
        }
        is << "</glorp-instrument>\n";

        const std::string instDir = "instruments/" + pId;
        if (!writer.addMemoryString(instDir + "/instrument.xml", is.str()))
        {
            outError = "Failed to write " + instDir + "/instrument.xml";
            return false;
        }

        for (const auto &z : p.zones)
        {
            const std::string zoneDir = instDir + "/" + z.name;
            std::ostringstream zs;
            zs << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
            zs << "<glorp-zone name=\"" << escapeXml(z.name) << "\" power=\"1.0\" " << "round-robin=\""
               << z.numRoundRobins << "\" " << "velocity-layers=\"" << z.numVelocityLayers << "\">\n";

            std::map<std::string, std::string> writtenWavSourceKey;

            for (const auto &hit : z.hits)
            {
                for (const auto &ms : hit.micSamples)
                {
                    if (checkCancelled())
                    {
                        std::error_code rmEc;
                        fs::remove(tempPath, rmEc);
                        return false;
                    }

                    const std::string micSubDir = sanitizeId(ms.mic.empty() ? "close" : ms.mic);
                    std::string wavName = ms.fileName.empty() ? (hit.name + ".wav") : ms.fileName;
                    std::string relWav = "samples/" + micSubDir + "/" + wavName;

                    // Distinguish distinct source files that happen to share the same basename
                    // (e.g. RR1/v01.wav vs RR2/v01.wav) so every round robin gets its own WAV entry.
                    const std::string srcKey = !ms.sourceDiskPath.empty() ? ("disk:" + ms.sourceDiskPath)
                                                                          : ("arc:" + ms.sourceArchivePath + "#"
                                                                             + std::to_string(ms.archiveOffset) + ":"
                                                                             + std::to_string(ms.archiveLength));
                    auto existingIt = writtenWavSourceKey.find(relWav);
                    if (existingIt != writtenWavSourceKey.end() && existingIt->second != srcKey)
                    {
                        wavName = "v" + std::to_string(hit.velocityLayerIndex + 1) + "_rr"
                                  + std::to_string(hit.roundRobinIndex + 1) + "_" + wavName;
                        relWav = "samples/" + micSubDir + "/" + wavName;
                    }

                    const std::string fullArcWav = zoneDir + "/" + relWav;

                    zs << "  <sample name=\"" << escapeXml(hit.name) << "\" " << "file=\"" << escapeXml(relWav) << "\" "
                       << "mic=\"" << escapeXml(ms.mic) << "\" " << "power=\"" << std::fixed << std::setprecision(4)
                       << hit.power << "\" " << "velocity=\"" << (hit.velocityLayerIndex + 1) << "\" "
                       << "round-robin=\"" << (hit.roundRobinIndex + 1) << "\"";
                    if (ms.fileChannel > 0)
                        zs << " channel=\"" << (ms.fileChannel + 1) << "\"";
                    zs << "/>\n";

                    if (writtenWavSourceKey.find(relWav) == writtenWavSourceKey.end())
                    {
                        writtenWavSourceKey[relWav] = srcKey;
                        std::error_code fec;
                        if (!ms.sourceDiskPath.empty() && fs::exists(ms.sourceDiskPath, fec))
                        {
                            writer.addFileFromDisk(fullArcWav, ms.sourceDiskPath);
                            prog.bytesWritten += static_cast<int64_t>(fs::file_size(ms.sourceDiskPath, fec));
                        }
                        else if (!ms.sourceArchivePath.empty() && ms.archiveOffset >= 0 && ms.archiveLength > 0)
                        {
                            writer.addSliceFromArchive(
                                fullArcWav, ms.sourceArchivePath, ms.archiveOffset, ms.archiveLength);
                            prog.bytesWritten += ms.archiveLength;
                        }
                        prog.currentFile++;
                        prog.currentItem = p.name + " / " + z.name + " / " + ms.mic + " — " + wavName;
                        if (onProgress)
                            onProgress(prog);
                    }
                }
            }

            for (const auto &c : z.chokes)
            {
                zs << "  <choke target=\"" << escapeXml(c.instrument) << "\" " << "time=\""
                   << static_cast<int>(c.chokeTimeMs) << "\"/>\n";
            }

            zs << "</glorp-zone>\n";
            writer.addMemoryString(zoneDir + "/zone.xml", zs.str());
        }
    }

    if (!writer.finalize())
    {
        outError = "Failed to finalize .glorpkit ZIP_STORED central directory";
        return false;
    }

    std::error_code ec;
    fs::rename(tempPath, targetPath, ec);
    if (ec)
    {
        fs::copy_file(tempPath, targetPath, fs::copy_options::overwrite_existing, ec);
        fs::remove(tempPath, ec);
    }

    return true;
}

//==============================================================================
bool GlorpKitProject::saveProjectFile(const std::string &projPath, std::string &outError) const
{
    const fs::path absProj = fs::absolute(projPath);
    const fs::path baseDir = absProj.parent_path();

    std::ofstream f(absProj, std::ios::binary | std::ios::trunc);
    if (!f.is_open())
    {
        outError = "Could not open project file for writing: " + projPath;
        return false;
    }

    auto makeRelPath = [&](const std::string &diskPath) -> std::string
    {
        if (diskPath.empty())
            return {};
        std::error_code ec;
        auto rel = fs::relative(fs::path(diskPath), baseDir, ec);
        if (!ec && !rel.empty())
        {
            std::string s = rel.generic_string();
            if (s.rfind("../../../../", 0) != 0)
                return s;
        }
        return {};
    };

    f << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    f << "<glorpproj version=\"3.0\" title=\"" << escapeXml(title) << "\" author=\"" << escapeXml(author)
      << "\" kit-version=\"" << escapeXml(version) << "\" license=\"" << escapeXml(license) << "\" samplerate=\""
      << sampleRate << "\" hit-glow-color=\"" << escapeXml(hitGlowColor) << "\">\n";

    if (!description.empty())
        f << "  <description>" << escapeXml(description) << "</description>\n";

    f << "  <mics>\n";
    for (const auto &m : mics)
    {
        f << "    <mic name=\"" << escapeXml(m.name) << "\" title=\"" << escapeXml(m.title.empty() ? m.name : m.title)
          << "\" default=\"" << std::fixed << std::setprecision(3) << m.defaultLevel << "\" pan=\"" << m.defaultPan
          << "\" stereo=\"" << (m.stereo ? "true" : "false") << "\" phase-invert=\""
          << (m.defaultPhaseInvert ? "true" : "false") << "\" output-bus=\"" << m.defaultOutputBus << "\" scope=\""
          << escapeXml(m.scope.empty() ? "shared" : m.scope) << "\" owner=\"" << escapeXml(m.ownerPieceId) << "\"/>\n";
    }
    f << "  </mics>\n";

    f << "  <pieces>\n";
    for (const auto &p : pieces)
    {
        f << "    <piece id=\"" << escapeXml(p.id) << "\" name=\"" << escapeXml(p.name) << "\" graphic=\""
          << escapeXml(p.graphicId) << "\" output-bus=\"" << p.outputBus << "\" choke-group=\""
          << escapeXml(p.chokeGroup) << "\" norm-x=\"" << std::fixed << std::setprecision(4) << p.normX
          << "\" norm-y=\"" << p.normY << "\" norm-w=\"" << p.normW << "\" z-order=\"" << p.zOrder << "\" visible=\""
          << (p.visible ? "true" : "false") << "\">\n";

        if (!p.customPngBytes.empty())
        {
            f << "      <custom-png filename=\"" << escapeXml(p.customPngFileName) << "\">"
              << encodeBase64(p.customPngBytes) << "</custom-png>\n";
        }

        for (const auto &z : p.zones)
        {
            const auto allNotes = z.getAllNotes();
            std::ostringstream nss;
            for (size_t ni = 0; ni < allNotes.size(); ++ni)
                nss << (ni > 0 ? "," : "") << allNotes[ni];

            f << "      <zone name=\"" << escapeXml(z.name) << "\" graphic=\"" << escapeXml(z.graphicId)
              << "\" notes=\"" << nss.str() << "\" vel-layers=\"" << z.numVelocityLayers << "\" rr=\""
              << z.numRoundRobins << "\">\n";

            for (const auto &c : z.chokes)
            {
                f << "        <choke instrument=\"" << escapeXml(c.instrument) << "\" zone=\"" << escapeXml(c.zone)
                  << "\" time=\"" << std::fixed << std::setprecision(1) << c.chokeTimeMs << "\"/>\n";
            }

            for (const auto &h : z.hits)
            {
                f << "        <hit name=\"" << escapeXml(h.name) << "\" power=\"" << std::fixed << std::setprecision(4)
                  << h.power << "\" vel=\"" << h.velocityLayerIndex << "\" rr=\"" << h.roundRobinIndex << "\">\n";
                for (const auto &ms : h.micSamples)
                {
                    const auto relP = makeRelPath(ms.sourceDiskPath);
                    f << "          <mic-sample mic=\"" << escapeXml(ms.mic) << "\" file=\"" << escapeXml(ms.fileName)
                      << "\" rel-path=\"" << escapeXml(relP) << "\" abs-path=\"" << escapeXml(ms.sourceDiskPath)
                      << "\" arc-path=\"" << escapeXml(ms.sourceArchivePath) << "\" arc-off=\"" << ms.archiveOffset
                      << "\" arc-len=\"" << ms.archiveLength << "\" ch=\"" << ms.fileChannel << "\" wav-ch=\""
                      << ms.wavChannels << "\"/>\n";
                }
                f << "        </hit>\n";
            }

            f << "      </zone>\n";
        }

        f << "    </piece>\n";
    }
    f << "  </pieces>\n";
    f << "</glorpproj>\n";

    return f.good();
}

bool GlorpKitProject::loadProjectFile(const std::string &projPath, std::string &outError)
{
    std::ifstream f(projPath, std::ios::binary);
    if (!f.is_open())
    {
        outError = "Could not open project file: " + projPath;
        return false;
    }

    std::ostringstream ss;
    ss << f.rdbuf();
    std::string xmlErr;
    auto root = parseXml(ss.str(), xmlErr);
    if (root == nullptr || root->tag != "glorpproj")
    {
        outError = xmlErr.empty() ? "Invalid .glorpproj file (expected <glorpproj> root)" : xmlErr;
        return false;
    }

    const fs::path baseDir = fs::absolute(projPath).parent_path();

    title = root->attribute("title", "Untitled Kit");
    author = root->attribute("author", "GlorpDrums User");
    version = root->attribute("kit-version", "3.0");
    license = root->attribute("license", "CC-BY-4.0");
    sampleRate = root->attributeInt("samplerate", 48000);
    hitGlowColor = root->attribute("hit-glow-color", "#ff8200");
    description.clear();
    if (auto *d = root->child("description"))
        description = d->text;

    loadedFilePath = projPath;
    projectFilePath = projPath;

    mics.clear();
    if (auto *micsNode = root->child("mics"))
    {
        for (auto *mn : micsNode->childrenNamed("mic"))
        {
            GlorpMic m;
            m.name = mn->attribute("name");
            m.title = mn->attribute("title", m.name);
            m.defaultLevel = mn->attributeFloat("default", 1.0f);
            m.defaultPan = mn->attributeFloat("pan", 0.0f);
            m.stereo = mn->attributeBool("stereo", false);
            m.defaultPhaseInvert = mn->attributeBool("phase-invert", false);
            m.defaultOutputBus = mn->attributeInt("output-bus", 0);
            m.scope = mn->attribute("scope", "shared");
            m.ownerPieceId = mn->attribute("owner");
            if (!m.name.empty())
                mics.push_back(std::move(m));
        }
    }
    if (mics.empty())
        mics.push_back({"close", "Close Mic (Direct)", 1.0f, 0.0f, false, false, 0, "shared", ""});

    pieces.clear();
    if (auto *piecesNode = root->child("pieces"))
    {
        for (auto *pn : piecesNode->childrenNamed("piece"))
        {
            EditablePiece p;
            p.id = pn->attribute("id");
            p.name = pn->attribute("name");
            p.graphicId = pn->attribute("graphic", "snare");
            p.outputBus = pn->attributeInt("output-bus", 0);
            p.chokeGroup = pn->attribute("choke-group", "none");
            p.normX = pn->attributeFloat("norm-x", 0.0f);
            p.normY = pn->attributeFloat("norm-y", 0.0f);
            p.normW = pn->attributeFloat("norm-w", 160.0f);
            p.zOrder = pn->attributeInt("z-order", static_cast<int>(pieces.size()) + 1);
            p.visible = pn->attributeBool("visible", true);
            p.hasCustomLayout = true;

            if (auto *pngNode = pn->child("custom-png"))
            {
                p.customPngFileName = pngNode->attribute("filename");
                p.customPngBytes = decodeBase64(pngNode->text);
            }

            for (auto *zn : pn->childrenNamed("zone"))
            {
                EditableZone z;
                z.name = zn->attribute("name", "head");
                z.graphicId = zn->attribute("graphic", p.graphicId);
                z.numVelocityLayers = std::clamp(zn->attributeInt("vel-layers", 5), 1, 32);
                z.numRoundRobins = std::clamp(zn->attributeInt("rr", 4), 1, 16);

                const auto notesStr = zn->attribute("notes");
                std::vector<int> parsedNotes;
                size_t start = 0;
                while (start < notesStr.size())
                {
                    auto comma = notesStr.find(',', start);
                    if (comma == std::string::npos)
                        comma = notesStr.size();
                    try
                    {
                        parsedNotes.push_back(std::stoi(notesStr.substr(start, comma - start)));
                    }
                    catch (...)
                    {
                    }
                    start = comma + 1;
                }
                z.setNotesList(parsedNotes);

                for (auto *cn : zn->childrenNamed("choke"))
                {
                    GlorpChokeTarget ct;
                    ct.instrument = cn->attribute("instrument");
                    ct.zone = cn->attribute("zone");
                    ct.chokeTimeMs = cn->attributeFloat("time", 40.0f);
                    z.chokes.push_back(std::move(ct));
                }

                for (auto *hn : zn->childrenNamed("hit"))
                {
                    EditableHit h;
                    h.name = hn->attribute("name");
                    h.power = hn->attributeFloat("power", 1.0f);
                    h.velocityLayerIndex = hn->attributeInt("vel", 0);
                    h.roundRobinIndex = hn->attributeInt("rr", 0);

                    for (auto *msn : hn->childrenNamed("mic-sample"))
                    {
                        EditableMicSample ms;
                        ms.mic = msn->attribute("mic", "close");
                        ms.fileName = msn->attribute("file");
                        const auto relP = msn->attribute("rel-path");
                        const auto absP = msn->attribute("abs-path");
                        std::error_code ec;
                        if (!relP.empty())
                        {
                            const auto resolved = fs::weakly_canonical(baseDir / fs::path(relP), ec);
                            if (!ec && fs::exists(resolved, ec))
                                ms.sourceDiskPath = resolved.string();
                        }
                        if (ms.sourceDiskPath.empty())
                            ms.sourceDiskPath = absP;

                        ms.sourceArchivePath = msn->attribute("arc-path");
                        try
                        {
                            ms.archiveOffset = std::stoll(msn->attribute("arc-off", "-1"));
                            ms.archiveLength = std::stoll(msn->attribute("arc-len", "-1"));
                        }
                        catch (...)
                        {
                        }
                        ms.fileChannel = msn->attributeInt("ch", 0);
                        ms.wavChannels = msn->attributeInt("wav-ch", 1);
                        h.micSamples.push_back(std::move(ms));
                    }
                    z.hits.push_back(std::move(h));
                }

                p.zones.push_back(std::move(z));
            }

            pieces.push_back(std::move(p));
        }
    }

    normalizeZOrders();
    return true;
}

//==============================================================================
DrumKit GlorpKitProject::buildRuntimeDrumKit() const
{
    DrumKit kit;
    kit.isNativeGlorpKit = true;
    kit.title = title;
    kit.author = author;
    kit.version = version;
    kit.license = license;
    kit.description = description;
    kit.hitGlowColor = hitGlowColor;
    kit.declaredSampleRate = sampleRate;

    for (const auto &m : mics)
    {
        KitChannel kc;
        kc.name = m.name;
        kc.title = m.title.empty() ? m.name : m.title;
        kc.source = m.name;
        kc.stereo = m.stereo;
        kc.defaultLevel = m.defaultLevel;
        kc.defaultPan = m.defaultPan;
        kc.defaultPhaseInvert = m.defaultPhaseInvert;
        kc.defaultOutputBus = m.defaultOutputBus;
        kc.scope = m.scope;
        kc.ownerPieceId = m.ownerPieceId;
        kit.channels.push_back(std::move(kc));
    }

    if (kit.channels.empty())
        kit.channels.push_back({"close", "Close Mic", "close"});

    for (const auto &p : pieces)
    {
        DrumKit::LogicalPiece lp;
        lp.name = p.name;
        lp.id = p.id;
        lp.graphic = p.graphicId;
        lp.outputBus = p.outputBus;
        lp.chokeGroup = p.chokeGroup;
        lp.normX = p.normX;
        lp.normY = p.normY;
        lp.normW = p.normW;
        lp.zOrder = p.zOrder;
        lp.hasCustomLayout = true;
        lp.customPngBytes = p.customPngBytes;

        for (const auto &z : p.zones)
        {
            Instrument inst;
            inst.name = p.name + "." + z.name;
            inst.displayName = p.name + " " + z.name;
            inst.logicalName = p.name;
            inst.zoneName = z.name;
            inst.bleedPiece = pieceForInstrumentName(p.name);
            inst.group = p.chokeGroup;
            inst.outputBus = p.outputBus;
            inst.index = static_cast<int>(kit.instruments.size());

            for (const auto &hit : z.hits)
            {
                SampleHit sh;
                sh.name = hit.name;
                sh.power = hit.power;

                for (const auto &ms : hit.micSamples)
                {
                    AudioFileRef ref;
                    ref.channel = ms.mic;
                    ref.fileChannel = ms.fileChannel;
                    if (!ms.sourceDiskPath.empty())
                    {
                        ref.file = ms.sourceDiskPath;
                    }
                    else if (!ms.sourceArchivePath.empty() && ms.archiveOffset >= 0)
                    {
                        inst.archivePath = ms.sourceArchivePath;
                        ref.file = ms.fileName;
                        ref.archiveOffset = ms.archiveOffset;
                        ref.archiveLength = ms.archiveLength;
                    }
                    sh.audioFiles.push_back(std::move(ref));
                }

                if (!sh.audioFiles.empty())
                    inst.samples.push_back(std::move(sh));
            }

            // Build resolvedChannels directly
            inst.resolvedChannels.assign(inst.samples.size(), {});
            for (size_t s = 0; s < inst.samples.size(); ++s)
            {
                for (size_t a = 0; a < inst.samples[s].audioFiles.size(); ++a)
                {
                    const auto &af = inst.samples[s].audioFiles[a];
                    Instrument::ChannelSource cs;
                    cs.kitChannel = (kit.indexOfKitChannel(af.channel) >= 0) ? af.channel : kit.channels.front().name;
                    cs.audioFileIndex = static_cast<int>(a);
                    cs.main = true;
                    cs.bleed = 1.0f;
                    inst.resolvedChannels[s].push_back(std::move(cs));
                }
            }

            const auto allNotes = z.getAllNotes();
            for (int n : allNotes)
                kit.suggestedMap[n] = inst.displayName;

            DrumKit::ZoneItem zi;
            zi.name = z.name;
            zi.samplerIndex = inst.index;
            zi.note = z.note;
            zi.altNote = z.altNote;
            zi.notes = allNotes;
            zi.graphic = z.graphicId;
            lp.zones.push_back(std::move(zi));

            kit.instruments.push_back(std::move(inst));
        }

        kit.logicalPieces.push_back(std::move(lp));
    }

    return kit;
}

DrumKit GlorpKitProject::buildSingleZoneRuntimeDrumKit(int pieceIndex, int zoneIndex) const
{
    DrumKit kit;
    kit.isNativeGlorpKit = true;
    kit.title = title;
    kit.declaredSampleRate = sampleRate;

    for (const auto &m : mics)
    {
        KitChannel kc;
        kc.name = m.name;
        kc.title = m.title.empty() ? m.name : m.title;
        kc.source = m.name;
        kc.stereo = m.stereo;
        kc.defaultLevel = m.defaultLevel;
        kc.defaultPan = m.defaultPan;
        kc.defaultPhaseInvert = m.defaultPhaseInvert;
        kc.defaultOutputBus = m.defaultOutputBus;
        kc.scope = m.scope;
        kc.ownerPieceId = m.ownerPieceId;
        kit.channels.push_back(std::move(kc));
    }
    if (kit.channels.empty())
        kit.channels.push_back({"close", "Close Mic", "close"});

    if (pieceIndex < 0 || pieceIndex >= static_cast<int>(pieces.size()))
        return kit;
    const auto &p = pieces[static_cast<size_t>(pieceIndex)];
    if (zoneIndex < 0 || zoneIndex >= static_cast<int>(p.zones.size()))
        return kit;
    const auto &z = p.zones[static_cast<size_t>(zoneIndex)];

    Instrument inst;
    inst.name = p.name + "." + z.name;
    inst.displayName = p.name + " " + z.name;
    inst.logicalName = p.name;
    inst.zoneName = z.name;
    inst.bleedPiece = pieceForInstrumentName(p.name);
    inst.group = p.chokeGroup;
    inst.outputBus = p.outputBus;
    inst.index = 0;

    for (const auto &hit : z.hits)
    {
        SampleHit sh;
        sh.name = hit.name;
        sh.power = hit.power;
        for (const auto &ms : hit.micSamples)
        {
            AudioFileRef ref;
            ref.channel = ms.mic;
            ref.fileChannel = ms.fileChannel;
            if (!ms.sourceDiskPath.empty())
            {
                ref.file = ms.sourceDiskPath;
            }
            else if (!ms.sourceArchivePath.empty() && ms.archiveOffset >= 0)
            {
                inst.archivePath = ms.sourceArchivePath;
                ref.file = ms.fileName;
                ref.archiveOffset = ms.archiveOffset;
                ref.archiveLength = ms.archiveLength;
            }
            sh.audioFiles.push_back(std::move(ref));
        }
        if (!sh.audioFiles.empty())
            inst.samples.push_back(std::move(sh));
    }

    inst.resolvedChannels.assign(inst.samples.size(), {});
    for (size_t s = 0; s < inst.samples.size(); ++s)
    {
        for (size_t a = 0; a < inst.samples[s].audioFiles.size(); ++a)
        {
            const auto &af = inst.samples[s].audioFiles[a];
            Instrument::ChannelSource cs;
            cs.kitChannel = (kit.indexOfKitChannel(af.channel) >= 0) ? af.channel : kit.channels.front().name;
            cs.audioFileIndex = static_cast<int>(a);
            cs.main = true;
            cs.bleed = 1.0f;
            inst.resolvedChannels[s].push_back(std::move(cs));
        }
    }

    kit.instruments.push_back(std::move(inst));
    return kit;
}

//==============================================================================
int GlorpKitProject::findMicIndex(const std::string &micName) const
{
    for (size_t i = 0; i < mics.size(); ++i)
        if (mics[i].name == micName)
            return static_cast<int>(i);
    return -1;
}

int GlorpKitProject::findOrCreateMic(const std::string &name,
                                     const std::string &titleIn,
                                     const std::string &scopeIn,
                                     const std::string &ownerPieceIdIn,
                                     bool stereoIn)
{
    const std::string cleanId = sanitizeId(name);
    for (size_t i = 0; i < mics.size(); ++i)
        if (mics[i].name == name || mics[i].name == cleanId)
            return static_cast<int>(i);

    GlorpMic m;
    m.name = name.empty() ? cleanId : name;
    m.title = titleIn.empty() ? m.name : titleIn;
    m.scope = scopeIn.empty() ? "shared" : scopeIn;
    m.ownerPieceId = (m.scope == "piece") ? ownerPieceIdIn : "";
    m.stereo = stereoIn;
    m.defaultLevel = 1.0f;
    m.defaultPan = 0.0f;
    mics.push_back(std::move(m));
    return static_cast<int>(mics.size()) - 1;
}

std::vector<int> GlorpKitProject::getSharedMicIndices() const
{
    std::vector<int> out;
    for (size_t i = 0; i < mics.size(); ++i)
        if (mics[i].scope != "piece" || mics[i].ownerPieceId.empty())
            out.push_back(static_cast<int>(i));
    return out;
}

std::vector<int> GlorpKitProject::getPieceLocalMicIndices(const std::string &pieceId) const
{
    std::vector<int> out;
    if (pieceId.empty())
        return out;
    const std::string norm = sanitizeId(pieceId);
    for (size_t i = 0; i < mics.size(); ++i)
    {
        if (mics[i].scope == "piece" && (mics[i].ownerPieceId == pieceId || sanitizeId(mics[i].ownerPieceId) == norm))
        {
            out.push_back(static_cast<int>(i));
        }
    }
    return out;
}

std::vector<int> GlorpKitProject::getRelevantMicIndicesForPiece(int pieceIndex) const
{
    std::vector<int> out;
    if (pieceIndex >= 0 && pieceIndex < static_cast<int>(pieces.size()))
    {
        auto local = getPieceLocalMicIndices(pieces[static_cast<size_t>(pieceIndex)].id);
        out.insert(out.end(), local.begin(), local.end());
    }
    auto shared = getSharedMicIndices();
    for (int idx : shared)
        if (std::find(out.begin(), out.end(), idx) == out.end())
            out.push_back(idx);
    return out;
}

int GlorpKitProject::countSamplesUsingMic(const std::string &micName) const
{
    int count = 0;
    for (const auto &p : pieces)
        for (const auto &z : p.zones)
            for (const auto &h : z.hits)
                for (const auto &ms : h.micSamples)
                    if (ms.mic == micName)
                        ++count;
    return count;
}

int GlorpKitProject::countZoneHitsWithMic(int pieceIndex, int zoneIndex, const std::string &micName) const
{
    if (pieceIndex < 0 || pieceIndex >= static_cast<int>(pieces.size()))
        return 0;
    const auto &p = pieces[static_cast<size_t>(pieceIndex)];
    if (zoneIndex < 0 || zoneIndex >= static_cast<int>(p.zones.size()))
        return 0;
    int count = 0;
    for (const auto &h : p.zones[static_cast<size_t>(zoneIndex)].hits)
        if (h.findMicSample(micName) != nullptr)
            ++count;
    return count;
}

void GlorpKitProject::autoAssignDawBusesByGroup()
{
    for (auto &m : mics)
    {
        std::string low = sanitizeId(m.name + "_" + m.title + "_" + m.ownerPieceId);
        if (low.find("kick") != std::string::npos || low.find("bd") != std::string::npos
            || low.find("sub") != std::string::npos)
            m.defaultOutputBus = 1; // Out 3/4
        else if (low.find("snare") != std::string::npos || low.find("sd") != std::string::npos)
            m.defaultOutputBus = 2; // Out 5/6
        else if (low.find("hat") != std::string::npos || low.find("hh") != std::string::npos)
            m.defaultOutputBus = 3; // Out 7/8
        else if (low.find("tom") != std::string::npos || low.find("floor") != std::string::npos
                 || low.find("ftom") != std::string::npos)
            m.defaultOutputBus = 4; // Out 9/10
        else if (low.find("oh") != std::string::npos || low.find("overhead") != std::string::npos)
            m.defaultOutputBus = 5; // Out 11/12
        else if (low.find("room") != std::string::npos || low.find("amb") != std::string::npos
                 || low.find("hall") != std::string::npos)
            m.defaultOutputBus = 6; // Out 13/14
        else if (low.find("ride") != std::string::npos || low.find("crash") != std::string::npos
                 || low.find("cym") != std::string::npos)
            m.defaultOutputBus = 7; // Out 15/16
        else
            m.defaultOutputBus = 0; // Main 1/2
    }
}

KitAuditReport GlorpKitProject::auditKit() const
{
    KitAuditReport rep;
    rep.pieceCount = static_cast<int>(pieces.size());

    std::map<int, std::vector<std::tuple<int, int, std::string>>> noteOwners;
    std::error_code ec;

    for (size_t pi = 0; pi < pieces.size(); ++pi)
    {
        const auto &p = pieces[pi];
        for (size_t zi = 0; zi < p.zones.size(); ++zi)
        {
            const auto &z = p.zones[zi];
            rep.zoneCount++;

            // Track MIDI note collisions across zones
            for (int n : z.getAllNotes())
                noteOwners[n].emplace_back(static_cast<int>(pi), static_cast<int>(zi), p.name + " / " + z.name);

            if (z.hits.empty())
            {
                rep.issues.push_back({KitAuditIssue::Severity::warning,
                                      "Empty Zone",
                                      p.name + " / " + z.name + " has no samples mapped",
                                      static_cast<int>(pi),
                                      static_cast<int>(zi)});
                continue;
            }

            // Collect all mics used by at least one hit in this zone
            std::set<std::string> activeZoneMics;
            for (const auto &h : z.hits)
                for (const auto &ms : h.micSamples)
                    activeZoneMics.insert(ms.mic);

            std::set<std::string> seenInZone;
            int missingMicsInZone = 0;

            for (const auto &h : z.hits)
            {
                rep.hitCount++;

                if (activeZoneMics.size() > 1 && h.micSamples.size() < activeZoneMics.size())
                {
                    ++missingMicsInZone;
                    rep.incompleteHitCount++;
                }

                for (const auto &ms : h.micSamples)
                {
                    const std::string key = sanitizeId(ms.mic) + "/" + ms.fileName;
                    if (!seenInZone.insert(key).second)
                        continue;

                    rep.totalSampleFiles++;
                    bool exists = false;
                    if (!ms.sourceDiskPath.empty() && fs::exists(ms.sourceDiskPath, ec))
                    {
                        exists = true;
                        rep.estimatedArchiveBytes += static_cast<int64_t>(fs::file_size(ms.sourceDiskPath, ec));
                    }
                    else if (!ms.sourceArchivePath.empty() && ms.archiveOffset >= 0 && ms.archiveLength > 0
                             && fs::exists(ms.sourceArchivePath, ec))
                    {
                        exists = true;
                        rep.estimatedArchiveBytes += ms.archiveLength;
                    }

                    if (!exists)
                    {
                        rep.missingFileCount++;
                        if (rep.missingFileCount <= 25)
                        {
                            rep.issues.push_back({KitAuditIssue::Severity::error,
                                                  "Missing File",
                                                  p.name + " / " + z.name + " [" + ms.mic + "]: " + ms.fileName,
                                                  static_cast<int>(pi),
                                                  static_cast<int>(zi)});
                        }
                    }
                }
            }

            if (missingMicsInZone > 0)
            {
                rep.issues.push_back({KitAuditIssue::Severity::warning,
                                      "Incomplete Mics",
                                      p.name + " / " + z.name + ": " + std::to_string(missingMicsInZone)
                                          + " hit(s) missing one or more zone mics",
                                      static_cast<int>(pi),
                                      static_cast<int>(zi)});
            }
        }
    }

    for (const auto &[noteNum, owners] : noteOwners)
    {
        if (owners.size() > 1)
        {
            rep.duplicateNoteCount++;
            std::string desc = "MIDI Note " + std::to_string(noteNum) + " shared by: ";
            for (size_t i = 0; i < owners.size(); ++i)
                desc += (i > 0 ? ", " : "") + std::get<2>(owners[i]);
            rep.issues.push_back({KitAuditIssue::Severity::warning,
                                  "Duplicate Note",
                                  desc,
                                  std::get<0>(owners.front()),
                                  std::get<1>(owners.front())});
        }
    }

    return rep;
}

//==============================================================================
int GlorpKitProject::getSamplerIndexForZone(int pieceIndex, int zoneIndex) const
{
    int count = 0;
    for (size_t p = 0; p < pieces.size(); ++p)
    {
        for (size_t z = 0; z < pieces[p].zones.size(); ++z)
        {
            if ((int) p == pieceIndex && (int) z == zoneIndex)
                return count;
            count++;
        }
    }
    return -1;
}

bool GlorpKitProject::renamePiece(int pieceIndex, const std::string &newName, const std::string &newId)
{
    if (pieceIndex < 0 || pieceIndex >= (int) pieces.size())
        return false;
    if (newName.empty())
        return false;

    const std::string oldName = pieces[(size_t) pieceIndex].name;
    pieces[(size_t) pieceIndex].name = newName;
    if (!newId.empty())
        pieces[(size_t) pieceIndex].id = newId;

    // Update choke targets referencing the old piece name
    for (auto &p : pieces)
        for (auto &z : p.zones)
            for (auto &c : z.chokes)
                if (c.instrument == oldName)
                    c.instrument = newName;

    return true;
}

bool GlorpKitProject::renameMic(int micIndex, const std::string &newName)
{
    if (micIndex < 0 || micIndex >= (int) mics.size())
        return false;
    if (newName.empty())
        return false;

    const std::string oldMic = mics[(size_t) micIndex].name;
    mics[(size_t) micIndex].name = newName;
    mics[(size_t) micIndex].title = newName;

    // Propagate mic rename to all sample layers across all pieces and zones
    for (auto &p : pieces)
        for (auto &z : p.zones)
            for (auto &h : z.hits)
                for (auto &ms : h.micSamples)
                    if (ms.mic == oldMic)
                        ms.mic = newName;

    return true;
}

bool GlorpKitProject::renameZone(int pieceIndex, int zoneIndex, const std::string &newName)
{
    if (pieceIndex < 0 || pieceIndex >= (int) pieces.size())
        return false;
    auto &p = pieces[(size_t) pieceIndex];
    if (zoneIndex < 0 || zoneIndex >= (int) p.zones.size())
        return false;
    if (newName.empty())
        return false;

    const std::string oldZone = p.zones[(size_t) zoneIndex].name;
    p.zones[(size_t) zoneIndex].name = newName;

    // Update choke targets referencing old zone on this piece
    for (auto &otherP : pieces)
        for (auto &otherZ : otherP.zones)
            for (auto &c : otherZ.chokes)
                if (c.instrument == p.name && c.zone == oldZone)
                    c.zone = newName;

    return true;
}

bool GlorpKitProject::deleteZone(int pieceIndex, int zoneIndex, std::string &outError)
{
    if (pieceIndex < 0 || pieceIndex >= (int) pieces.size())
    {
        outError = "Invalid piece index";
        return false;
    }
    auto &p = pieces[(size_t) pieceIndex];
    if (p.zones.size() <= 1)
    {
        outError = "Cannot delete the only articulation zone of a kit piece";
        return false;
    }
    if (zoneIndex < 0 || zoneIndex >= (int) p.zones.size())
    {
        outError = "Invalid zone index";
        return false;
    }

    p.zones.erase(p.zones.begin() + zoneIndex);
    return true;
}

bool GlorpKitProject::deleteMic(int micIndex, std::string &outError)
{
    if (micIndex < 0 || micIndex >= (int) mics.size())
    {
        outError = "Invalid mic index";
        return false;
    }
    if (mics.size() <= 1)
    {
        outError = "Cannot delete the only microphone channel";
        return false;
    }

    const std::string deletedMic = mics[(size_t) micIndex].name;
    const std::string fallbackMic = mics[micIndex == 0 ? 1 : 0].name;

    for (auto &p : pieces)
    {
        for (auto &z : p.zones)
        {
            for (auto &h : z.hits)
            {
                for (auto &ms : h.micSamples)
                {
                    if (ms.mic == deletedMic)
                        ms.mic = fallbackMic;
                }
            }
        }
    }

    mics.erase(mics.begin() + micIndex);
    return true;
}

bool GlorpKitProject::relinkSamplesFromDirectory(const std::string &directoryPath)
{
    if (directoryPath.empty())
        return false;

    std::error_code ec;
    if (!fs::exists(directoryPath, ec) || !fs::is_directory(directoryPath, ec))
        return false;

    std::map<std::string, std::string> foundFiles;
    for (const auto &entry :
         fs::recursive_directory_iterator(directoryPath, fs::directory_options::skip_permission_denied, ec))
    {
        if (entry.is_regular_file(ec))
            foundFiles[entry.path().filename().string()] = entry.path().string();
    }

    bool anyRelinked = false;
    for (auto &p : pieces)
    {
        for (auto &z : p.zones)
        {
            for (auto &h : z.hits)
            {
                for (auto &ms : h.micSamples)
                {
                    if (!fs::exists(ms.sourceDiskPath, ec))
                    {
                        auto it = foundFiles.find(ms.fileName);
                        if (it != foundFiles.end())
                        {
                            ms.sourceDiskPath = it->second;
                            anyRelinked = true;
                        }
                    }
                }
            }
        }
    }
    return anyRelinked;
}

bool GlorpKitProject::setPieceMicrophone(int pieceIndex, const std::string &micName, const std::string &oldMicToReplace)
{
    if (pieceIndex < 0 || pieceIndex >= (int) pieces.size() || micName.empty())
        return false;

    bool micExists = false;
    for (const auto &m : mics)
    {
        if (m.name == micName)
        {
            micExists = true;
            break;
        }
    }
    if (!micExists)
        addChannel(micName);

    auto &p = pieces[(size_t) pieceIndex];
    for (auto &z : p.zones)
    {
        for (auto &h : z.hits)
        {
            for (auto &ms : h.micSamples)
            {
                if (oldMicToReplace.empty() || ms.mic == oldMicToReplace)
                    ms.mic = micName;
            }
        }
    }
    return true;
}

bool GlorpKitProject::setZoneMicrophone(int pieceIndex,
                                        int zoneIndex,
                                        const std::string &micName,
                                        const std::string &oldMicToReplace)
{
    if (pieceIndex < 0 || pieceIndex >= (int) pieces.size() || micName.empty())
        return false;
    auto &p = pieces[(size_t) pieceIndex];
    if (zoneIndex < 0 || zoneIndex >= (int) p.zones.size())
        return false;

    bool micExists = false;
    for (const auto &m : mics)
    {
        if (m.name == micName)
        {
            micExists = true;
            break;
        }
    }
    if (!micExists)
        addChannel(micName);

    auto &z = p.zones[(size_t) zoneIndex];
    for (auto &h : z.hits)
    {
        for (auto &ms : h.micSamples)
        {
            if (oldMicToReplace.empty() || ms.mic == oldMicToReplace)
                ms.mic = micName;
        }
    }
    return true;
}

std::string GlorpKitProject::getPieceDominantMicrophone(int pieceIndex) const
{
    if (pieceIndex < 0 || pieceIndex >= (int) pieces.size())
        return mics.empty() ? "close" : mics.front().name;

    std::map<std::string, int> counts;
    const auto &p = pieces[(size_t) pieceIndex];
    for (const auto &z : p.zones)
    {
        for (const auto &h : z.hits)
        {
            for (const auto &ms : h.micSamples)
            {
                if (!ms.mic.empty())
                    counts[ms.mic]++;
            }
        }
    }

    std::string bestMic;
    int maxCount = -1;
    for (const auto &pair : counts)
    {
        if (pair.second > maxCount)
        {
            maxCount = pair.second;
            bestMic = pair.first;
        }
    }

    if (bestMic.empty())
        return mics.empty() ? "close" : mics.front().name;

    return bestMic;
}

std::string GlorpKitProject::getZoneDominantMicrophone(int pieceIndex, int zoneIndex) const
{
    if (pieceIndex < 0 || pieceIndex >= (int) pieces.size())
        return mics.empty() ? "close" : mics.front().name;

    const auto &p = pieces[(size_t) pieceIndex];
    if (zoneIndex < 0 || zoneIndex >= (int) p.zones.size())
        return mics.empty() ? "close" : mics.front().name;

    std::map<std::string, int> counts;
    const auto &z = p.zones[(size_t) zoneIndex];
    for (const auto &h : z.hits)
    {
        for (const auto &ms : h.micSamples)
        {
            if (!ms.mic.empty())
                counts[ms.mic]++;
        }
    }

    std::string bestMic;
    int maxCount = -1;
    for (const auto &pair : counts)
    {
        if (pair.second > maxCount)
        {
            maxCount = pair.second;
            bestMic = pair.first;
        }
    }

    if (bestMic.empty())
        return mics.empty() ? "close" : mics.front().name;

    return bestMic;
}

} // namespace glorp
