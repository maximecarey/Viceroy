#include "colonize/SaveGame.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>

namespace Colonize {

namespace {

enum class ExtValueType : uint8_t {
    Bool = 1,
    Int32 = 2,
    UInt32 = 3,
    String = 4
};

uint32_t crc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            const uint32_t mask = (crc & 1u) ? 0xEDB88320u : 0u;
            crc = (crc >> 1) ^ mask;
        }
    }
    return ~crc;
}

void writeU16LE(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
}

void writeU32LE(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
}

uint16_t readU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) |
           (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t readU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

bool isReservedExtensionKey(std::string_view key) {
    return key == "classic_sav_incompatible" ||
           key == "enforce_classic_limits" ||
           key == "max_units" ||
           key == "max_colonies" ||
           key == "allow_river_navigation";
}

void appendBytes(std::vector<uint8_t>& out, const void* data, size_t size) {
    if (size == 0) {
        return;
    }
    const auto* ptr = static_cast<const uint8_t*>(data);
    out.insert(out.end(), ptr, ptr + size);
}

bool readBytes(const uint8_t* src, size_t totalSize, size_t& pos, void* dst, size_t count) {
    if (count > totalSize - pos) {
        return false;
    }
    if (count > 0) {
        std::memcpy(dst, src + pos, count);
        pos += count;
    }
    return true;
}

bool readExactU32LE(const uint8_t* src, size_t totalSize, size_t& pos, uint32_t& out) {
    if (4 > totalSize - pos) {
        return false;
    }
    out = readU32LE(src + pos);
    pos += 4;
    return true;
}

void appendRecordBool(std::vector<uint8_t>& out, std::string_view key, bool val) {
    if (key.size() > 0xFFFFu) {
        return;
    }
    out.push_back(static_cast<uint8_t>(ExtValueType::Bool));
    writeU16LE(out, static_cast<uint16_t>(key.size()));
    out.insert(out.end(), key.begin(), key.end());
    writeU16LE(out, 1);
    out.push_back(val ? 1 : 0);
}

void appendRecordU32(std::vector<uint8_t>& out, std::string_view key, uint32_t val) {
    if (key.size() > 0xFFFFu) {
        return;
    }
    out.push_back(static_cast<uint8_t>(ExtValueType::UInt32));
    writeU16LE(out, static_cast<uint16_t>(key.size()));
    out.insert(out.end(), key.begin(), key.end());
    writeU16LE(out, 4);
    writeU32LE(out, val);
}

void appendRecordI32(std::vector<uint8_t>& out, std::string_view key, int32_t val) {
    if (key.size() > 0xFFFFu) {
        return;
    }
    out.push_back(static_cast<uint8_t>(ExtValueType::Int32));
    writeU16LE(out, static_cast<uint16_t>(key.size()));
    out.insert(out.end(), key.begin(), key.end());
    writeU16LE(out, 4);
    writeU32LE(out, static_cast<uint32_t>(val));
}

std::vector<uint8_t> serializeExtensionsPayload(const SaveExtensions& ext) {
    std::vector<uint8_t> payload;
    if (ext.classicSavIncompatible) {
        appendRecordBool(payload, "classic_sav_incompatible", true);
    }
    if (!ext.enforceClassicLimits) {
        appendRecordBool(payload, "enforce_classic_limits", false);
    }
    if (!ext.enforceClassicLimits || ext.maxUnits != static_cast<uint32_t>(MAX_UNITS)) {
        appendRecordU32(payload, "max_units", ext.maxUnits);
    }
    if (!ext.enforceClassicLimits || ext.maxColonies != static_cast<uint32_t>(MAX_COLONIES)) {
        appendRecordU32(payload, "max_colonies", ext.maxColonies);
    }
    if (ext.allowRiverNavigation) {
        appendRecordBool(payload, "allow_river_navigation", true);
    }
    for (const auto& [key, val] : ext.customBoolOptions) {
        if (!isReservedExtensionKey(key)) {
            appendRecordBool(payload, key, val);
        }
    }
    for (const auto& [key, val] : ext.customIntOptions) {
        if (!isReservedExtensionKey(key)) {
            appendRecordI32(payload, key, val);
        }
    }
    return payload;
}

std::vector<uint8_t> serializeExtensionsTrailer(const SaveExtensions& ext) {
    const std::vector<uint8_t> payload = serializeExtensionsPayload(ext);
    std::vector<uint8_t> trailer;
    trailer.reserve(20 + payload.size());
    trailer.insert(trailer.end(), kSaveExtensionMagic, kSaveExtensionMagic + 8);
    writeU16LE(trailer, kSaveExtensionVersion);
    writeU16LE(trailer, 0); // flags
    writeU32LE(trailer, static_cast<uint32_t>(payload.size()));
    writeU32LE(trailer, crc32(payload.data(), payload.size()));
    trailer.insert(trailer.end(), payload.begin(), payload.end());
    return trailer;
}

bool deserializeExtensionsPayload(
    const uint8_t* payload,
    size_t payloadSize,
    bool isVsv,
    SaveExtensions& outExt
) {
    SaveExtensions parsed;
    parsed.hasExtensionBlock = true;
    bool sawMaxUnits = false;
    bool sawMaxColonies = false;

    const uint32_t unitMaxCap = static_cast<uint32_t>(isVsv ? MAX_VSV_UNITS : MAX_EXTENDED_SAV_UNITS);
    const uint32_t colonyMaxCap = static_cast<uint32_t>(isVsv ? MAX_VSV_COLONIES : MAX_EXTENDED_SAV_COLONIES);

    size_t pos = 0;
    while (pos < payloadSize) {
        if (pos + 5 > payloadSize) {
            return false;
        }
        const uint8_t typeRaw = payload[pos];
        const uint16_t keyLen = readU16LE(payload + pos + 1);
        pos += 3;
        if (pos + keyLen + 2 > payloadSize) {
            return false;
        }
        std::string key(reinterpret_cast<const char*>(payload + pos), keyLen);
        pos += keyLen;
        const uint16_t valLen = readU16LE(payload + pos);
        pos += 2;
        if (pos + valLen > payloadSize) {
            return false;
        }
        const uint8_t* valPtr = payload + pos;
        pos += valLen;

        if (key == "classic_sav_incompatible") {
            if (typeRaw == static_cast<uint8_t>(ExtValueType::Bool) && valLen == 1) {
                parsed.classicSavIncompatible = (valPtr[0] != 0);
            }
        } else if (key == "enforce_classic_limits") {
            if (typeRaw == static_cast<uint8_t>(ExtValueType::Bool) && valLen == 1) {
                parsed.enforceClassicLimits = (valPtr[0] != 0);
            }
        } else if (key == "max_units") {
            if (typeRaw == static_cast<uint8_t>(ExtValueType::UInt32) && valLen == 4) {
                parsed.maxUnits = std::clamp<uint32_t>(readU32LE(valPtr), 1u, unitMaxCap);
                sawMaxUnits = true;
            }
        } else if (key == "max_colonies") {
            if (typeRaw == static_cast<uint8_t>(ExtValueType::UInt32) && valLen == 4) {
                parsed.maxColonies = std::clamp<uint32_t>(readU32LE(valPtr), 1u, colonyMaxCap);
                sawMaxColonies = true;
            }
        } else if (key == "allow_river_navigation") {
            if (typeRaw == static_cast<uint8_t>(ExtValueType::Bool) && valLen == 1) {
                parsed.allowRiverNavigation = (valPtr[0] != 0);
            }
        } else if (typeRaw == static_cast<uint8_t>(ExtValueType::Bool) && valLen == 1) {
            parsed.customBoolOptions[std::move(key)] = (valPtr[0] != 0);
        } else if (typeRaw == static_cast<uint8_t>(ExtValueType::Int32) && valLen == 4) {
            parsed.customIntOptions[std::move(key)] = static_cast<int32_t>(readU32LE(valPtr));
        }
    }

    if (!parsed.enforceClassicLimits) {
        if (!sawMaxUnits && parsed.maxUnits <= static_cast<uint32_t>(MAX_UNITS)) {
            parsed.maxUnits = static_cast<uint32_t>(MAX_EXTENDED_SAV_UNITS);
        }
        if (!sawMaxColonies && parsed.maxColonies <= static_cast<uint32_t>(MAX_COLONIES)) {
            parsed.maxColonies = colonyMaxCap;
        }
    }

    outExt = std::move(parsed);
    return true;
}

bool deserializeExtensionsTrailer(const std::vector<uint8_t>& trailing, SaveExtensions& outExt) {
    if (trailing.size() < 20 || std::memcmp(trailing.data(), kSaveExtensionMagic, 8) != 0) {
        return false;
    }
    const uint16_t version = readU16LE(trailing.data() + 8);
    if (version != kSaveExtensionVersion) {
        return false;
    }
    // bytes 10..11 reserved flags
    const uint32_t payloadSize = readU32LE(trailing.data() + 12);
    const uint32_t expectedCrc = readU32LE(trailing.data() + 16);
    if (payloadSize > trailing.size() - 20) {
        return false;
    }

    const uint8_t* payload = trailing.data() + 20;
    if (crc32(payload, payloadSize) != expectedCrc) {
        return false;
    }

    return deserializeExtensionsPayload(payload, payloadSize, /*isVsv=*/false, outExt);
}

bool readVsvPayloadAfterMagic(
    std::istream& file,
    std::streamoff fileSize,
    uint16_t& outFlags,
    std::vector<uint8_t>& outPayload
) {
    if (!file || fileSize < 20) {
        return false;
    }
    uint8_t rest[12]{};
    file.read(reinterpret_cast<char*>(rest), sizeof(rest));
    if (!file) {
        return false;
    }

    const uint16_t version = readU16LE(rest);
    if (version != kVsvVersion) {
        return false;
    }
    outFlags = readU16LE(rest + 2);
    const uint32_t payloadSize = readU32LE(rest + 4);
    const uint32_t expectedCrc = readU32LE(rest + 8);

    const uint64_t remainingBytes = static_cast<uint64_t>(fileSize) - 20ULL;
    if (static_cast<uint64_t>(payloadSize) != remainingBytes) {
        return false;
    }

    outPayload.resize(payloadSize);
    if (payloadSize > 0) {
        file.read(reinterpret_cast<char*>(outPayload.data()),
                  static_cast<std::streamsize>(payloadSize));
        if (!file) {
            return false;
        }
    }

    return crc32(outPayload.data(), outPayload.size()) == expectedCrc;
}

bool writeBufferAtomically(const std::string& path, const std::vector<uint8_t>& bytes) {
    const std::filesystem::path targetPath(path);
    if (targetPath.has_parent_path()) {
        std::error_code dirEc;
        std::filesystem::create_directories(targetPath.parent_path(), dirEc);
        if (dirEc) {
            return false;
        }
    }

    const std::string tmpPath = path + ".tmp";
    {
        std::ofstream file(tmpPath, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }
        if (!bytes.empty()) {
            file.write(reinterpret_cast<const char*>(bytes.data()),
                       static_cast<std::streamsize>(bytes.size()));
        }
        file.flush();
        if (!file.good()) {
            file.close();
            std::error_code ec;
            std::filesystem::remove(tmpPath, ec);
            return false;
        }
    }

    std::error_code ec;
    std::filesystem::rename(tmpPath, path, ec);
    if (ec) {
        std::filesystem::remove(tmpPath, ec);
        return false;
    }
    return true;
}

#pragma pack(push, 1)

struct DosColonyData {
    uint8_t x, y;
    char name[24];
    uint8_t nation;
    uint8_t layoutIndex;
    uint8_t statusFlags;
    uint8_t aiColonyFlags;
    uint8_t aiGarrisonNeeded;
    uint8_t population;
    uint8_t occupation[32];
    uint8_t profession[32];
    uint8_t colonistSkillProgress[16];
    int8_t tiles[8];
    SchoolSlotData schoolSlots[3];
    BuildingFlags buildings;
    CustomHouseFlags customHouse;
    uint8_t turnsSinceAIReeval;
    int8_t aiPrimaryExportCargo;
    uint8_t aiExtraDefendersNeeded;
    uint8_t turnsSinceShipVisit;
    uint16_t warehouseOverflowMask;
    uint16_t hammers;
    uint8_t buildingInProduction;
    uint8_t warehouseLevel;
    uint8_t capitolCount;
    uint8_t colonyTickAccum;
    uint16_t rushedOrBonusHammers;
    int16_t stock[16];
    uint8_t seenPopulation[NUM_NATIONS];
    uint8_t seenFortLevel[NUM_NATIONS];
    uint32_t rebelDividend;
    uint32_t rebelDivisor;
};
static_assert(sizeof(DosColonyData) == kDosColonyDataSize, "DosColonyData must be 202 bytes");
static_assert(offsetof(DosColonyData, population) == 31, "DosColonyData::population must be at offset 31");
static_assert(offsetof(DosColonyData, colonistSkillProgress) == 96, "DosColonyData::colonistSkillProgress must be at offset 96");
static_assert(offsetof(DosColonyData, hammers) == 146, "DosColonyData::hammers must be at offset 146");
static_assert(offsetof(DosColonyData, stock) == 154, "DosColonyData::stock must be at offset 154");
static_assert(offsetof(DosColonyData, seenPopulation) == 186, "DosColonyData::seenPopulation must be at offset 186");
static_assert(offsetof(DosColonyData, rebelDividend) == 194, "DosColonyData::rebelDividend must be at offset 194");

struct DosUnitData {
    uint8_t x, y;
    uint8_t type;
    uint8_t owner : 4;
    uint8_t royalFlags : 4;
    uint8_t statusFlags;
    uint8_t moves;
    int8_t homeSettlementIdx;
    char aiRole;
    uint8_t order;
    uint8_t gotoX;
    uint8_t gotoY;
    uint8_t lastMoveDir;
    uint8_t holdsOccupied;
    uint8_t cargoItem0 : 4;
    uint8_t cargoItem1 : 4;
    uint8_t cargoItem2 : 4;
    uint8_t cargoItem3 : 4;
    uint8_t cargoItem4 : 4;
    uint8_t cargoItem5 : 4;
    uint8_t cargoHold[6];
    uint8_t turnsWorked;
    uint8_t profession;
    TransportChain transportChain;
};
static_assert(sizeof(DosUnitData) == kDosUnitDataSize, "DosUnitData must be 28 bytes");

struct DosNationData {
    uint8_t nationFlags;
    uint8_t taxRate;
    uint8_t recruit[3];
    uint8_t taxIncreaseCount;
    uint8_t recruitCount;
    uint8_t foundingFatherBitmap[5];
    uint16_t libertyBellsTotal;
    uint16_t libertyBellsLastTurn;
    uint8_t unk3[2];
    int16_t nextFoundingFather;
    uint16_t foundingFatherCount;
    uint16_t ffcReserved;
    uint8_t villagesBurned;
    uint8_t rebelPercent;
    uint8_t unk4Reserved[4];
    uint16_t artilleryCount;
    uint16_t boycottBitmap;
    int32_t kingRefTaxPool;
    int32_t netTradeRevenue;
    uint32_t gold;
    uint16_t crosses;
    int16_t crossesNeeded;
    uint8_t lastSeaLaneX;
    uint8_t lastSeaLaneY;
    uint8_t euroRelation[4];
    uint8_t indianRelation[8];
    uint8_t treatyCooldown[NUM_NATIONS];
    uint8_t fatherOfferState;
    uint8_t fatherOfferOffset;
    int16_t lastColonyActionTurn;
    uint8_t aiFreeBuyCredits;
    uint8_t aiEuropeMusketsReserve;
    uint16_t aiEuropeHorsesReserve;
    TradeData trade;
};
static_assert(sizeof(DosNationData) == kDosNationDataSize, "DosNationData must be 316 bytes");
static_assert(offsetof(DosNationData, foundingFatherBitmap) == 7, "DosNationData::foundingFatherBitmap must be at offset 7");
static_assert(offsetof(DosNationData, rebelPercent) == 25, "DosNationData::rebelPercent must be at offset 25");
static_assert(offsetof(DosNationData, kingRefTaxPool) == 34, "DosNationData::kingRefTaxPool must be at offset 34");
static_assert(offsetof(DosNationData, gold) == 42, "DosNationData::gold must be at offset 42");
static_assert(offsetof(DosNationData, crossesNeeded) == 48, "DosNationData::crossesNeeded must be at offset 48");
static_assert(offsetof(DosNationData, lastSeaLaneX) == 50, "DosNationData::lastSeaLaneX must be at offset 50");
static_assert(offsetof(DosNationData, treatyCooldown) == 64, "DosNationData::treatyCooldown must be at offset 64");
static_assert(offsetof(DosNationData, trade) == 76, "DosNationData::trade must be at offset 76");

struct DosTribeData {
    uint8_t x, y;
    uint8_t nation;
    TribeState state;
    uint8_t population;
    int8_t mission;
    uint8_t growthProgress;
    int8_t refusedTradeCargo;
    int8_t lastCargoBought;
    int8_t lastCargoSold;
    int16_t alarm[NUM_NATIONS];
};
static_assert(sizeof(DosTribeData) == kDosTribeDataSize, "DosTribeData must be 18 bytes");
static_assert(offsetof(DosTribeData, alarm) == 10, "DosTribeData::alarm must be at offset 10");

struct DosIndianRelationsData {
    uint8_t capitalX;
    uint8_t capitalY;
    uint8_t level;
    uint8_t aiFlags;
    uint8_t unk2Reserved0;
    uint8_t landEncroachmentCount;
    uint8_t unk2Reserved2;
    uint8_t armedBraves;
    uint8_t horseHerds;
    uint8_t unk3Reserved;
    int16_t horsePool;
    int16_t tribalGoldTreasury;
    int16_t stock[16];
    int16_t turnContactState[NUM_NATIONS];
    int8_t tensionAccumulator[NUM_NATIONS];
    MeetingStatus meeting[4];
    uint8_t unk5Reserved[8];
    AggressionLevel aggr[4];
};
static_assert(sizeof(DosIndianRelationsData) == kDosIndianRelationsDataSize, "DosIndianRelationsData must be 78 bytes");
static_assert(offsetof(DosIndianRelationsData, horsePool) == 10, "DosIndianRelationsData::horsePool must be at offset 10");
static_assert(offsetof(DosIndianRelationsData, tribalGoldTreasury) == 12, "DosIndianRelationsData::tribalGoldTreasury must be at offset 12");
static_assert(offsetof(DosIndianRelationsData, stock) == 14, "DosIndianRelationsData::stock must be at offset 14");
static_assert(offsetof(DosIndianRelationsData, turnContactState) == 46, "DosIndianRelationsData::turnContactState must be at offset 46");
static_assert(offsetof(DosIndianRelationsData, tensionAccumulator) == 54, "DosIndianRelationsData::tensionAccumulator must be at offset 54");
static_assert(offsetof(DosIndianRelationsData, meeting) == 58, "DosIndianRelationsData::meeting must be at offset 58");
static_assert(offsetof(DosIndianRelationsData, aggr) == 70, "DosIndianRelationsData::aggr must be at offset 70");

#pragma pack(pop)

ColonyData fromDosColony(const DosColonyData& d) {
    ColonyData c{};
    c.x = d.x;
    c.y = d.y;
    std::memcpy(c.name, d.name, sizeof(c.name));
    c.nation = d.nation;
    c.layoutIndex = d.layoutIndex;
    c.statusFlags = d.statusFlags;
    c.aiColonyFlags = d.aiColonyFlags;
    c.aiGarrisonNeeded = d.aiGarrisonNeeded;
    c.population = d.population;
    std::memcpy(c.occupation, d.occupation, sizeof(c.occupation));
    std::memcpy(c.profession, d.profession, sizeof(c.profession));
    std::memcpy(c.colonistSkillProgress, d.colonistSkillProgress, sizeof(c.colonistSkillProgress));
    std::memcpy(c.tiles, d.tiles, sizeof(c.tiles));
    std::memcpy(c.schoolSlots, d.schoolSlots, sizeof(c.schoolSlots));
    c.buildings = d.buildings;
    c.customHouse = d.customHouse;
    c.turnsSinceAIReeval = d.turnsSinceAIReeval;
    c.aiPrimaryExportCargo = d.aiPrimaryExportCargo;
    c.aiExtraDefendersNeeded = d.aiExtraDefendersNeeded;
    c.turnsSinceShipVisit = d.turnsSinceShipVisit;
    c.warehouseOverflowMask = d.warehouseOverflowMask;
    c.hammers = d.hammers;
    c.buildingInProduction = d.buildingInProduction;
    c.warehouseLevel = d.warehouseLevel;
    c.capitolCount = d.capitolCount;
    c.colonyTickAccum = d.colonyTickAccum;
    c.rushedOrBonusHammers = d.rushedOrBonusHammers;
    std::memcpy(c.stock, d.stock, sizeof(c.stock));
    std::memcpy(c.seenPopulation, d.seenPopulation, sizeof(c.seenPopulation));
    std::memcpy(c.seenFortLevel, d.seenFortLevel, sizeof(c.seenFortLevel));
    c.rebelDividend = d.rebelDividend;
    c.rebelDivisor = d.rebelDivisor;
    return c;
}

bool toDosColony(const ColonyData& c, DosColonyData& out) {
    if (c.x > MAX_MAP_WIDTH || c.y > MAX_MAP_HEIGHT) {
        return false;
    }
    out.x = static_cast<uint8_t>(c.x);
    out.y = static_cast<uint8_t>(c.y);
    std::memcpy(out.name, c.name, sizeof(out.name));
    out.nation = c.nation;
    out.layoutIndex = c.layoutIndex;
    out.statusFlags = c.statusFlags;
    out.aiColonyFlags = c.aiColonyFlags;
    out.aiGarrisonNeeded = c.aiGarrisonNeeded;
    out.population = c.population;
    std::memcpy(out.occupation, c.occupation, sizeof(out.occupation));
    std::memcpy(out.profession, c.profession, sizeof(out.profession));
    std::memcpy(out.colonistSkillProgress, c.colonistSkillProgress, sizeof(out.colonistSkillProgress));
    std::memcpy(out.tiles, c.tiles, sizeof(out.tiles));
    std::memcpy(out.schoolSlots, c.schoolSlots, sizeof(out.schoolSlots));
    out.buildings = c.buildings;
    out.customHouse = c.customHouse;
    out.turnsSinceAIReeval = c.turnsSinceAIReeval;
    out.aiPrimaryExportCargo = c.aiPrimaryExportCargo;
    out.aiExtraDefendersNeeded = c.aiExtraDefendersNeeded;
    out.turnsSinceShipVisit = c.turnsSinceShipVisit;
    out.warehouseOverflowMask = c.warehouseOverflowMask;
    out.hammers = c.hammers;
    out.buildingInProduction = c.buildingInProduction;
    out.warehouseLevel = c.warehouseLevel;
    out.capitolCount = c.capitolCount;
    out.colonyTickAccum = c.colonyTickAccum;
    out.rushedOrBonusHammers = c.rushedOrBonusHammers;
    std::memcpy(out.stock, c.stock, sizeof(out.stock));
    std::memcpy(out.seenPopulation, c.seenPopulation, sizeof(out.seenPopulation));
    std::memcpy(out.seenFortLevel, c.seenFortLevel, sizeof(out.seenFortLevel));
    out.rebelDividend = c.rebelDividend;
    out.rebelDivisor = c.rebelDivisor;
    return true;
}

UnitData fromDosUnit(const DosUnitData& d) {
    UnitData u{};
    u.x = d.x;
    u.y = d.y;
    u.type = d.type;
    u.owner = d.owner;
    u.royalFlags = d.royalFlags;
    u.statusFlags = d.statusFlags;
    u.moves = d.moves;
    u.homeSettlementIdx = d.homeSettlementIdx;
    u.aiRole = d.aiRole;
    u.order = d.order;
    u.gotoX = d.gotoX;
    u.gotoY = d.gotoY;
    u.europeTransitEncoded = (d.type != 0xFF && d.x >= 228 && d.x <= 247)
        ? static_cast<uint8_t>(((d.x - 228) / 4) + 1)
        : 0;
    u.lastMoveDir = d.lastMoveDir;
    u.holdsOccupied = d.holdsOccupied;
    u.cargoItem0 = d.cargoItem0;
    u.cargoItem1 = d.cargoItem1;
    u.cargoItem2 = d.cargoItem2;
    u.cargoItem3 = d.cargoItem3;
    u.cargoItem4 = d.cargoItem4;
    u.cargoItem5 = d.cargoItem5;
    std::memcpy(u.cargoHold, d.cargoHold, sizeof(u.cargoHold));
    u.turnsWorked = d.turnsWorked;
    u.profession = d.profession;
    u.transportChain = d.transportChain;
    return u;
}

bool toDosUnit(const UnitData& u, DosUnitData& out) {
    if (u.gotoX > 255 || u.gotoY > 255 ||
        u.homeSettlementIdx < -128 || u.homeSettlementIdx > 127) {
        return false;
    }
    if (u.isInEuropeOrTransit()) {
        const uint8_t stateRaw = static_cast<uint8_t>(u.getEuropeTransitState());
        if (u.x >= 228 && u.x <= 247 && u.y <= 255 && ((u.x - 228) / 4) == stateRaw) {
            out.x = static_cast<uint8_t>(u.x);
            out.y = static_cast<uint8_t>(u.y);
        } else {
            const uint8_t coord = static_cast<uint8_t>(228 + stateRaw * 4 + (u.owner & 3));
            out.x = coord;
            out.y = coord;
        }
    } else if (u.type == 0xFF) {
        if (u.x > 255 || u.y > 255) {
            return false;
        }
        out.x = static_cast<uint8_t>(u.x);
        out.y = static_cast<uint8_t>(u.y);
    } else {
        if (u.x > MAX_MAP_WIDTH || u.y > MAX_MAP_HEIGHT) {
            return false;
        }
        out.x = static_cast<uint8_t>(u.x);
        out.y = static_cast<uint8_t>(u.y);
    }
    out.type = u.type;
    out.owner = u.owner;
    out.royalFlags = u.royalFlags;
    out.statusFlags = u.statusFlags;
    out.moves = u.moves;
    out.homeSettlementIdx = static_cast<int8_t>(u.homeSettlementIdx);
    out.aiRole = u.aiRole;
    out.order = u.order;
    out.gotoX = static_cast<uint8_t>(u.gotoX);
    out.gotoY = static_cast<uint8_t>(u.gotoY);
    out.lastMoveDir = u.lastMoveDir;
    out.holdsOccupied = u.holdsOccupied;
    out.cargoItem0 = u.cargoItem0;
    out.cargoItem1 = u.cargoItem1;
    out.cargoItem2 = u.cargoItem2;
    out.cargoItem3 = u.cargoItem3;
    out.cargoItem4 = u.cargoItem4;
    out.cargoItem5 = u.cargoItem5;
    std::memcpy(out.cargoHold, u.cargoHold, sizeof(out.cargoHold));
    out.turnsWorked = u.turnsWorked;
    out.profession = u.profession;
    out.transportChain = u.transportChain;
    return true;
}

NationData fromDosNation(const DosNationData& d) {
    NationData n{};
    n.nationFlags = d.nationFlags;
    n.taxRate = d.taxRate;
    std::memcpy(n.recruit, d.recruit, sizeof(n.recruit));
    n.taxIncreaseCount = d.taxIncreaseCount;
    n.recruitCount = d.recruitCount;
    std::memcpy(n.foundingFatherBitmap, d.foundingFatherBitmap, sizeof(n.foundingFatherBitmap));
    n.libertyBellsTotal = d.libertyBellsTotal;
    n.libertyBellsLastTurn = d.libertyBellsLastTurn;
    std::memcpy(n.unk3, d.unk3, sizeof(n.unk3));
    n.nextFoundingFather = d.nextFoundingFather;
    n.foundingFatherCount = d.foundingFatherCount;
    n.ffcReserved = d.ffcReserved;
    n.villagesBurned = d.villagesBurned;
    n.rebelPercent = d.rebelPercent;
    std::memcpy(n.unk4Reserved, d.unk4Reserved, sizeof(n.unk4Reserved));
    n.artilleryCount = d.artilleryCount;
    n.boycottBitmap = d.boycottBitmap;
    n.kingRefTaxPool = d.kingRefTaxPool;
    n.netTradeRevenue = d.netTradeRevenue;
    n.gold = d.gold;
    n.crosses = d.crosses;
    n.crossesNeeded = d.crossesNeeded;
    n.lastSeaLaneX = d.lastSeaLaneX;
    n.lastSeaLaneY = d.lastSeaLaneY;
    std::memcpy(n.euroRelation, d.euroRelation, sizeof(n.euroRelation));
    std::memcpy(n.indianRelation, d.indianRelation, sizeof(n.indianRelation));
    std::memcpy(n.treatyCooldown, d.treatyCooldown, sizeof(n.treatyCooldown));
    n.fatherOfferState = d.fatherOfferState;
    n.fatherOfferOffset = d.fatherOfferOffset;
    n.lastColonyActionTurn = d.lastColonyActionTurn;
    n.aiFreeBuyCredits = d.aiFreeBuyCredits;
    n.aiEuropeMusketsReserve = d.aiEuropeMusketsReserve;
    n.aiEuropeHorsesReserve = d.aiEuropeHorsesReserve;
    n.trade = d.trade;
    return n;
}

bool toDosNation(const NationData& n, DosNationData& out) {
    if (n.lastSeaLaneX > MAX_MAP_WIDTH || n.lastSeaLaneY > MAX_MAP_HEIGHT) {
        return false;
    }
    out.nationFlags = n.nationFlags;
    out.taxRate = n.taxRate;
    std::memcpy(out.recruit, n.recruit, sizeof(out.recruit));
    out.taxIncreaseCount = n.taxIncreaseCount;
    out.recruitCount = n.recruitCount;
    std::memcpy(out.foundingFatherBitmap, n.foundingFatherBitmap, sizeof(out.foundingFatherBitmap));
    out.libertyBellsTotal = n.libertyBellsTotal;
    out.libertyBellsLastTurn = n.libertyBellsLastTurn;
    std::memcpy(out.unk3, n.unk3, sizeof(out.unk3));
    out.nextFoundingFather = n.nextFoundingFather;
    out.foundingFatherCount = n.foundingFatherCount;
    out.ffcReserved = n.ffcReserved;
    out.villagesBurned = n.villagesBurned;
    out.rebelPercent = n.rebelPercent;
    std::memcpy(out.unk4Reserved, n.unk4Reserved, sizeof(out.unk4Reserved));
    out.artilleryCount = n.artilleryCount;
    out.boycottBitmap = n.boycottBitmap;
    out.kingRefTaxPool = n.kingRefTaxPool;
    out.netTradeRevenue = n.netTradeRevenue;
    out.gold = n.gold;
    out.crosses = n.crosses;
    out.crossesNeeded = n.crossesNeeded;
    out.lastSeaLaneX = static_cast<uint8_t>(n.lastSeaLaneX);
    out.lastSeaLaneY = static_cast<uint8_t>(n.lastSeaLaneY);
    std::memcpy(out.euroRelation, n.euroRelation, sizeof(out.euroRelation));
    std::memcpy(out.indianRelation, n.indianRelation, sizeof(out.indianRelation));
    std::memcpy(out.treatyCooldown, n.treatyCooldown, sizeof(out.treatyCooldown));
    out.fatherOfferState = n.fatherOfferState;
    out.fatherOfferOffset = n.fatherOfferOffset;
    out.lastColonyActionTurn = n.lastColonyActionTurn;
    out.aiFreeBuyCredits = n.aiFreeBuyCredits;
    out.aiEuropeMusketsReserve = n.aiEuropeMusketsReserve;
    out.aiEuropeHorsesReserve = n.aiEuropeHorsesReserve;
    out.trade = n.trade;
    return true;
}

TribeData fromDosTribe(const DosTribeData& d) {
    TribeData t{};
    t.x = d.x;
    t.y = d.y;
    t.nation = d.nation;
    t.state = d.state;
    t.population = d.population;
    t.mission = d.mission;
    t.growthProgress = d.growthProgress;
    t.refusedTradeCargo = d.refusedTradeCargo;
    t.lastCargoBought = d.lastCargoBought;
    t.lastCargoSold = d.lastCargoSold;
    std::memcpy(t.alarm, d.alarm, sizeof(t.alarm));
    return t;
}

bool toDosTribe(const TribeData& t, DosTribeData& out) {
    if (t.x > MAX_MAP_WIDTH || t.y > MAX_MAP_HEIGHT) {
        return false;
    }
    out.x = static_cast<uint8_t>(t.x);
    out.y = static_cast<uint8_t>(t.y);
    out.nation = t.nation;
    out.state = t.state;
    out.population = t.population;
    out.mission = t.mission;
    out.growthProgress = t.growthProgress;
    out.refusedTradeCargo = t.refusedTradeCargo;
    out.lastCargoBought = t.lastCargoBought;
    out.lastCargoSold = t.lastCargoSold;
    std::memcpy(out.alarm, t.alarm, sizeof(out.alarm));
    return true;
}

IndianRelationsData fromDosIndianRelations(const DosIndianRelationsData& d) {
    IndianRelationsData r{};
    r.capitalX = d.capitalX;
    r.capitalY = d.capitalY;
    r.level = d.level;
    r.aiFlags = d.aiFlags;
    r.unk2Reserved0 = d.unk2Reserved0;
    r.landEncroachmentCount = d.landEncroachmentCount;
    r.unk2Reserved2 = d.unk2Reserved2;
    r.armedBraves = d.armedBraves;
    r.horseHerds = d.horseHerds;
    r.unk3Reserved = d.unk3Reserved;
    r.horsePool = d.horsePool;
    r.tribalGoldTreasury = d.tribalGoldTreasury;
    std::memcpy(r.stock, d.stock, sizeof(r.stock));
    std::memcpy(r.turnContactState, d.turnContactState, sizeof(r.turnContactState));
    std::memcpy(r.tensionAccumulator, d.tensionAccumulator, sizeof(r.tensionAccumulator));
    std::memcpy(r.meeting, d.meeting, sizeof(r.meeting));
    std::memcpy(r.unk5Reserved, d.unk5Reserved, sizeof(r.unk5Reserved));
    std::memcpy(r.aggr, d.aggr, sizeof(r.aggr));
    return r;
}

bool toDosIndianRelations(const IndianRelationsData& r, DosIndianRelationsData& out) {
    if (r.capitalX > MAX_MAP_WIDTH || r.capitalY > MAX_MAP_HEIGHT) {
        return false;
    }
    out.capitalX = static_cast<uint8_t>(r.capitalX);
    out.capitalY = static_cast<uint8_t>(r.capitalY);
    out.level = r.level;
    out.aiFlags = r.aiFlags;
    out.unk2Reserved0 = r.unk2Reserved0;
    out.landEncroachmentCount = r.landEncroachmentCount;
    out.unk2Reserved2 = r.unk2Reserved2;
    out.armedBraves = r.armedBraves;
    out.horseHerds = r.horseHerds;
    out.unk3Reserved = r.unk3Reserved;
    out.horsePool = r.horsePool;
    out.tribalGoldTreasury = r.tribalGoldTreasury;
    std::memcpy(out.stock, r.stock, sizeof(out.stock));
    std::memcpy(out.turnContactState, r.turnContactState, sizeof(out.turnContactState));
    std::memcpy(out.tensionAccumulator, r.tensionAccumulator, sizeof(out.tensionAccumulator));
    std::memcpy(out.meeting, r.meeting, sizeof(out.meeting));
    std::memcpy(out.unk5Reserved, r.unk5Reserved, sizeof(out.unk5Reserved));
    std::memcpy(out.aggr, r.aggr, sizeof(out.aggr));
    return true;
}

} // namespace

bool SaveGame::parseExtensionsTrailer(const std::vector<uint8_t>& trailing, SaveExtensions& outExt) {
    return deserializeExtensionsTrailer(trailing, outExt);
}

// ============================================================================
// SaveGame Implementation
// ============================================================================

bool SaveGame::load(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return false;
    }

    const std::streamoff fileSize = file.tellg();
    file.seekg(0, std::ios::beg);
    return loadFromStream(file, fileSize);
}

bool SaveGame::isVsvPath(const std::string& path) {
    if (path.size() < 4) {
        return false;
    }
    const size_t dotPos = path.find_last_of('.');
    if (dotPos == std::string::npos || dotPos + 4 != path.size()) {
        return false;
    }
    std::string ext = path.substr(dotPos);
    for (char& ch : ext) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return ext == ".vsv";
}

bool SaveGame::parseVsvSummaryFromStream(
    std::istream& file,
    std::streamoff fileSize,
    SaveGameHeader& outHeader,
    std::array<PlayerData, NUM_NATIONS>& outPlayers
) {
    if (!file || fileSize < 20) {
        return false;
    }
    char magic[8]{};
    file.read(magic, 8);
    if (!file || std::memcmp(magic, kVsvMagic, 8) != 0) {
        return false;
    }

    uint16_t flags = 0;
    std::vector<uint8_t> payload;
    if (!readVsvPayloadAfterMagic(file, fileSize, flags, payload)) {
        return false;
    }
    (void)flags;

    const size_t minSummaryBytes = sizeof(SaveGameHeader) + sizeof(PlayerData) * NUM_NATIONS;
    if (payload.size() < minSummaryBytes) {
        return false;
    }

    size_t pos = 0;
    SaveGameHeader hdr{};
    std::array<PlayerData, NUM_NATIONS> players{};
    if (!readBytes(payload.data(), payload.size(), pos, &hdr, sizeof(SaveGameHeader)) ||
        !readBytes(payload.data(), payload.size(), pos, players.data(), sizeof(PlayerData) * NUM_NATIONS)) {
        return false;
    }
    if (std::strncmp(hdr.signature, "COLONIZE", 8) != 0) {
        return false;
    }

    outHeader = hdr;
    outPlayers = players;
    return true;
}

bool SaveGame::loadFromStream(std::istream& file, std::streamoff fileSize) {
    if (!file || fileSize < 8) {
        return false;
    }

    char first8[8]{};
    file.read(first8, sizeof(first8));
    if (!file) {
        return false;
    }

    if (std::memcmp(first8, kVsvMagic, 8) == 0) {
        return loadVsvFromStream(file, fileSize, first8);
    }
    if (std::strncmp(first8, "COLONIZE", 8) == 0) {
        return loadSavFromStream(file, fileSize, first8);
    }
    return false;
}

bool SaveGame::loadSavFromStream(std::istream& file, std::streamoff fileSize, const char first8[8]) {
    if (!file || fileSize < static_cast<std::streamoff>(sizeof(SaveGameHeader))) {
        return false;
    }

    SaveGame tmp;
    tmp.loadedFromVsv_ = false;

    // Copy already-read first 8 signature bytes and read the remaining header bytes
    std::memcpy(&tmp.header_, first8, 8);
    file.read(reinterpret_cast<char*>(&tmp.header_) + 8, sizeof(SaveGameHeader) - 8);
    if (!file) {
        return false;
    }

    // Validate signature
    if (std::strncmp(tmp.header_.signature, "COLONIZE", 8) != 0) {
        return false;
    }

    // Validate counts and dynamic map bounds (allow extended limits when validated by trailer below)
    if (tmp.header_.unitCount > MAX_EXTENDED_SAV_UNITS ||
        tmp.header_.colonyCount > MAX_EXTENDED_SAV_COLONIES ||
        tmp.header_.tribeCount > MAX_TRIBES ||
        tmp.header_.tradeRouteCount > MAX_TRADE_ROUTES) {
        return false;
    }

    if (tmp.header_.mapSizeX < MIN_MAP_WIDTH || tmp.header_.mapSizeY < MIN_MAP_HEIGHT ||
        tmp.header_.mapSizeX > MAX_MAP_WIDTH || tmp.header_.mapSizeY > MAX_MAP_HEIGHT) {
        return false;
    }

    // Verify expected fixed + dynamic payload size before allocating vectors/map
    const uint64_t mapLayerBytes =
        static_cast<uint64_t>(tmp.header_.mapSizeX) * static_cast<uint64_t>(tmp.header_.mapSizeY);
    const uint64_t expectedMinSize =
        sizeof(SaveGameHeader) +
        sizeof(PlayerData) * NUM_NATIONS +
        sizeof(OtherData) +
        static_cast<uint64_t>(tmp.header_.colonyCount) * kDosColonyDataSize +
        static_cast<uint64_t>(tmp.header_.unitCount) * kDosUnitDataSize +
        kDosNationDataSize * NUM_NATIONS +
        static_cast<uint64_t>(tmp.header_.tribeCount) * kDosTribeDataSize +
        kDosIndianRelationsDataSize * NUM_INDIAN_NATIONS +
        sizeof(StuffData) +
        mapLayerBytes * 4 +
        sizeof(TailData) +
        static_cast<uint64_t>(tmp.header_.tradeRouteCount) * sizeof(TradeRouteData);
    if (static_cast<uint64_t>(fileSize) < expectedMinSize) {
        return false;
    }

    // Read player data
    file.read(reinterpret_cast<char*>(tmp.players_.data()), sizeof(PlayerData) * NUM_NATIONS);
    if (!file) {
        return false;
    }

    // Read other section
    file.read(reinterpret_cast<char*>(&tmp.other_), sizeof(OtherData));
    if (!file) {
        return false;
    }

    // Read colonies (packed DOS 202-byte structs -> widened ColonyData)
    tmp.colonies_.resize(tmp.header_.colonyCount);
    if (tmp.header_.colonyCount > 0) {
        std::vector<DosColonyData> dosColonies(tmp.header_.colonyCount);
        file.read(reinterpret_cast<char*>(dosColonies.data()), sizeof(DosColonyData) * tmp.header_.colonyCount);
        if (!file) {
            return false;
        }
        for (size_t i = 0; i < dosColonies.size(); ++i) {
            tmp.colonies_[i] = fromDosColony(dosColonies[i]);
        }
    }

    // Read units (packed DOS 28-byte structs -> widened UnitData with explicit europeTransitEncoded)
    tmp.units_.resize(tmp.header_.unitCount);
    if (tmp.header_.unitCount > 0) {
        std::vector<DosUnitData> dosUnits(tmp.header_.unitCount);
        file.read(reinterpret_cast<char*>(dosUnits.data()), sizeof(DosUnitData) * tmp.header_.unitCount);
        if (!file) {
            return false;
        }
        for (size_t i = 0; i < dosUnits.size(); ++i) {
            tmp.units_[i] = fromDosUnit(dosUnits[i]);
        }
    }

    // Read nations
    {
        std::array<DosNationData, NUM_NATIONS> dosNations{};
        file.read(reinterpret_cast<char*>(dosNations.data()), sizeof(DosNationData) * NUM_NATIONS);
        if (!file) {
            return false;
        }
        for (int i = 0; i < NUM_NATIONS; ++i) {
            tmp.nations_[i] = fromDosNation(dosNations[i]);
        }
    }

    // Read tribes
    tmp.tribes_.resize(tmp.header_.tribeCount);
    if (tmp.header_.tribeCount > 0) {
        std::vector<DosTribeData> dosTribes(tmp.header_.tribeCount);
        file.read(reinterpret_cast<char*>(dosTribes.data()), sizeof(DosTribeData) * tmp.header_.tribeCount);
        if (!file) {
            return false;
        }
        for (size_t i = 0; i < dosTribes.size(); ++i) {
            tmp.tribes_[i] = fromDosTribe(dosTribes[i]);
        }
    }

    // Read Indian relations
    {
        std::array<DosIndianRelationsData, NUM_INDIAN_NATIONS> dosRelations{};
        file.read(reinterpret_cast<char*>(dosRelations.data()), sizeof(DosIndianRelationsData) * NUM_INDIAN_NATIONS);
        if (!file) {
            return false;
        }
        for (int i = 0; i < NUM_INDIAN_NATIONS; ++i) {
            tmp.indianRelations_[i] = fromDosIndianRelations(dosRelations[i]);
        }
    }

    // Read stuff section
    file.read(reinterpret_cast<char*>(&tmp.stuff_), sizeof(StuffData));
    if (!file) {
        return false;
    }

    // Read map dynamically according to tmp.header_.mapSizeX x tmp.header_.mapSizeY
    tmp.map_.resize(tmp.header_.mapSizeX, tmp.header_.mapSizeY);
    for (int l = 0; l < 4; ++l) {
        file.read(reinterpret_cast<char*>(tmp.map_.layer[l].data()),
                  static_cast<std::streamsize>(tmp.map_.layer[l].size()));
        if (!file) {
            return false;
        }
    }

    // Read tail section
    file.read(reinterpret_cast<char*>(&tmp.tail_), sizeof(TailData));
    if (!file) {
        return false;
    }

    // Zero trade routes before optional read so short trailing sections never leave garbage
    std::memset(tmp.tradeRoutes_.data(), 0, sizeof(TradeRouteData) * MAX_TRADE_ROUTES);
    file.read(reinterpret_cast<char*>(tmp.tradeRoutes_.data()), sizeof(TradeRouteData) * MAX_TRADE_ROUTES);
    if (tmp.header_.tradeRouteCount > 0) {
        const std::streamsize bytesRead = file.gcount();
        const std::streamsize requiredBytes =
            static_cast<std::streamsize>(tmp.header_.tradeRouteCount * sizeof(TradeRouteData));
        if (bytesRead < requiredBytes) {
            return false;
        }
    }
    for (size_t r = 0; r < tmp.header_.tradeRouteCount && r < MAX_TRADE_ROUTES; ++r) {
        auto& route = tmp.tradeRoutes_[r];
        const size_t stopCount = std::min<size_t>(route.entries, 4);
        for (size_t s = 0; s < stopCount; ++s) {
            if (route.entry[s].destination == DOS_TRADE_ROUTE_DEST_EUROPE) {
                route.entry[s].destination = TRADE_ROUTE_DEST_EUROPE;
            }
        }
    }

    // Check for optional magic-tagged extension trailer ("VCRYEXT\0") after TradeRouteData[12]
    if (file.good() && file.gcount() == static_cast<std::streamsize>(sizeof(TradeRouteData) * MAX_TRADE_ROUTES)) {
        std::vector<uint8_t> trailing(
            (std::istreambuf_iterator<char>(file)),
            std::istreambuf_iterator<char>()
        );
        if (trailing.size() >= 8 && std::memcmp(trailing.data(), kSaveExtensionMagic, 8) == 0) {
            if (!deserializeExtensionsTrailer(trailing, tmp.extensions_)) {
                return false;
            }
        }
    }

    // Reject counts above classic DOS caps unless an authentic extension block disables classic limits
    if ((tmp.header_.unitCount > MAX_UNITS || tmp.header_.colonyCount > MAX_COLONIES) &&
        (!tmp.extensions_.hasExtensionBlock || tmp.extensions_.enforceClassicLimits)) {
        return false;
    }

    *this = std::move(tmp);
    return true;
}

bool SaveGame::loadVsvFromStream(std::istream& file, std::streamoff fileSize, const char first8[8]) {
    if (!file || std::memcmp(first8, kVsvMagic, 8) != 0) {
        return false;
    }

    uint16_t flags = 0;
    std::vector<uint8_t> payload;
    if (!readVsvPayloadAfterMagic(file, fileSize, flags, payload)) {
        return false;
    }

    SaveGame tmp;
    tmp.loadedFromVsv_ = true;

    const uint8_t* p = payload.data();
    const size_t total = payload.size();
    size_t pos = 0;

    if (!readBytes(p, total, pos, &tmp.header_, sizeof(SaveGameHeader)) ||
        std::strncmp(tmp.header_.signature, "COLONIZE", 8) != 0) {
        return false;
    }

    if (!readBytes(p, total, pos, tmp.players_.data(), sizeof(PlayerData) * NUM_NATIONS) ||
        !readBytes(p, total, pos, &tmp.other_, sizeof(OtherData))) {
        return false;
    }

    uint32_t colonyCount = 0;
    if (!readExactU32LE(p, total, pos, colonyCount) || colonyCount > static_cast<uint32_t>(MAX_VSV_COLONIES)) {
        return false;
    }
    tmp.colonies_.resize(colonyCount);
    if (!readBytes(p, total, pos, tmp.colonies_.data(), sizeof(ColonyData) * colonyCount)) {
        return false;
    }

    uint32_t unitCount = 0;
    if (!readExactU32LE(p, total, pos, unitCount) || unitCount > static_cast<uint32_t>(MAX_VSV_UNITS)) {
        return false;
    }
    tmp.units_.resize(unitCount);
    if (!readBytes(p, total, pos, tmp.units_.data(), sizeof(UnitData) * unitCount)) {
        return false;
    }

    if (!readBytes(p, total, pos, tmp.nations_.data(), sizeof(NationData) * NUM_NATIONS)) {
        return false;
    }

    uint32_t tribeCount = 0;
    if (!readExactU32LE(p, total, pos, tribeCount) || tribeCount > static_cast<uint32_t>(MAX_VSV_TRIBES)) {
        return false;
    }
    tmp.tribes_.resize(tribeCount);
    if (!readBytes(p, total, pos, tmp.tribes_.data(), sizeof(TribeData) * tribeCount)) {
        return false;
    }

    if (!readBytes(p, total, pos, tmp.indianRelations_.data(), sizeof(IndianRelationsData) * NUM_INDIAN_NATIONS) ||
        !readBytes(p, total, pos, &tmp.stuff_, sizeof(StuffData))) {
        return false;
    }

    uint32_t mapW = 0;
    uint32_t mapH = 0;
    if (!readExactU32LE(p, total, pos, mapW) ||
        !readExactU32LE(p, total, pos, mapH) ||
        mapW < static_cast<uint32_t>(MIN_MAP_WIDTH) ||
        mapH < static_cast<uint32_t>(MIN_MAP_HEIGHT) ||
        mapW > static_cast<uint32_t>(MAX_VSV_MAP_WIDTH) ||
        mapH > static_cast<uint32_t>(MAX_VSV_MAP_HEIGHT)) {
        return false;
    }
    tmp.map_.resize(static_cast<int>(mapW), static_cast<int>(mapH));
    for (int l = 0; l < 4; ++l) {
        if (!readBytes(p, total, pos, tmp.map_.layer[l].data(), tmp.map_.layer[l].size())) {
            return false;
        }
    }

    if (!readBytes(p, total, pos, &tmp.tail_, sizeof(TailData))) {
        return false;
    }

    uint32_t storedRouteSlots = 0;
    if (!readExactU32LE(p, total, pos, storedRouteSlots) ||
        storedRouteSlots != static_cast<uint32_t>(MAX_TRADE_ROUTES) ||
        tmp.header_.tradeRouteCount > MAX_TRADE_ROUTES) {
        return false;
    }
    std::memset(tmp.tradeRoutes_.data(), 0, sizeof(TradeRouteData) * MAX_TRADE_ROUTES);
    if (!readBytes(p, total, pos, tmp.tradeRoutes_.data(), sizeof(TradeRouteData) * MAX_TRADE_ROUTES)) {
        return false;
    }

    uint32_t extSize = 0;
    if (!readExactU32LE(p, total, pos, extSize) || extSize > total - pos) {
        return false;
    }
    if (extSize > 0) {
        if (!deserializeExtensionsPayload(p + pos, extSize, /*isVsv=*/true, tmp.extensions_)) {
            return false;
        }
        pos += extSize;
    }
    if (pos != total) {
        return false;
    }

    tmp.header_.colonyCount = static_cast<uint16_t>(std::min<size_t>(tmp.colonies_.size(), 65535u));
    tmp.header_.unitCount = static_cast<uint16_t>(std::min<size_t>(tmp.units_.size(), 65535u));
    tmp.header_.tribeCount = static_cast<uint16_t>(std::min<size_t>(tmp.tribes_.size(), 65535u));
    tmp.header_.mapSizeX = static_cast<uint16_t>(tmp.map_.width);
    tmp.header_.mapSizeY = static_cast<uint16_t>(tmp.map_.height);
    if ((flags & kVsvFlagClassicSavIncompatible) != 0) {
        tmp.extensions_.classicSavIncompatible = true;
    }
    tmp.extensions_.hasExtensionBlock = !tmp.extensions_.isDefault();

    *this = std::move(tmp);
    return true;
}

bool SaveGame::save(const std::string& path) const {
    return isVsvPath(path) ? saveVsv(path) : saveSav(path);
}

bool SaveGame::saveSav(const std::string& path) const {
    if (path.empty()) {
        return false;
    }
    const size_t unitCap = extensions_.enforceClassicLimits
        ? static_cast<size_t>(MAX_UNITS)
        : static_cast<size_t>(MAX_EXTENDED_SAV_UNITS);
    const size_t colonyCap = extensions_.enforceClassicLimits
        ? static_cast<size_t>(MAX_COLONIES)
        : static_cast<size_t>(MAX_EXTENDED_SAV_COLONIES);
    if (colonies_.size() > colonyCap ||
        units_.size() > unitCap ||
        tribes_.size() > MAX_TRIBES ||
        header_.tradeRouteCount > MAX_TRADE_ROUTES) {
        return false;
    }
    for (const auto& [k, _] : extensions_.customBoolOptions) {
        if (k.size() > 0xFFFFu) {
            return false;
        }
    }
    for (const auto& [k, _] : extensions_.customIntOptions) {
        if (k.size() > 0xFFFFu) {
            return false;
        }
    }
    if (map_.width < MIN_MAP_WIDTH || map_.height < MIN_MAP_HEIGHT ||
        map_.width > MAX_MAP_WIDTH || map_.height > MAX_MAP_HEIGHT) {
        return false;
    }
    const size_t expectedLayerSize = static_cast<size_t>(map_.width) * static_cast<size_t>(map_.height);
    for (int l = 0; l < 4; ++l) {
        if (map_.layer[l].size() != expectedLayerSize) {
            return false;
        }
    }

    // Convert runtime widened structs to packed classic MS-DOS wire representations before touching disk
    std::vector<DosColonyData> dosColonies(colonies_.size());
    for (size_t i = 0; i < colonies_.size(); ++i) {
        if (!toDosColony(colonies_[i], dosColonies[i])) {
            return false;
        }
    }
    std::vector<DosUnitData> dosUnits(units_.size());
    for (size_t i = 0; i < units_.size(); ++i) {
        if (!toDosUnit(units_[i], dosUnits[i])) {
            return false;
        }
    }
    std::array<DosNationData, NUM_NATIONS> dosNations{};
    for (int i = 0; i < NUM_NATIONS; ++i) {
        if (!toDosNation(nations_[i], dosNations[i])) {
            return false;
        }
    }
    std::vector<DosTribeData> dosTribes(tribes_.size());
    for (size_t i = 0; i < tribes_.size(); ++i) {
        if (!toDosTribe(tribes_[i], dosTribes[i])) {
            return false;
        }
    }
    std::array<DosIndianRelationsData, NUM_INDIAN_NATIONS> dosRelations{};
    for (int i = 0; i < NUM_INDIAN_NATIONS; ++i) {
        if (!toDosIndianRelations(indianRelations_[i], dosRelations[i])) {
            return false;
        }
    }
    std::array<TradeRouteData, MAX_TRADE_ROUTES> dosRoutes = tradeRoutes_;
    for (size_t r = 0; r < header_.tradeRouteCount && r < MAX_TRADE_ROUTES; ++r) {
        auto& route = dosRoutes[r];
        const size_t stopCount = std::min<size_t>(route.entries, 4);
        for (size_t s = 0; s < stopCount; ++s) {
            if (route.entry[s].destination == TRADE_ROUTE_DEST_EUROPE) {
                route.entry[s].destination = DOS_TRADE_ROUTE_DEST_EUROPE;
            } else if (route.entry[s].destination >= DOS_TRADE_ROUTE_DEST_EUROPE) {
                return false;
            }
        }
    }

    const std::string tmpPath = path + ".tmp";
    {
        std::ofstream file(tmpPath, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }

        // Update header counts & map dimensions
        SaveGameHeader headerCopy = header_;
        headerCopy.colonyCount = static_cast<uint16_t>(colonies_.size());
        headerCopy.unitCount = static_cast<uint16_t>(units_.size());
        headerCopy.tribeCount = static_cast<uint16_t>(tribes_.size());
        headerCopy.mapSizeX = static_cast<uint16_t>(map_.width);
        headerCopy.mapSizeY = static_cast<uint16_t>(map_.height);

        // Write header
        file.write(reinterpret_cast<const char*>(&headerCopy), sizeof(SaveGameHeader));
        // Write player data
        file.write(reinterpret_cast<const char*>(players_.data()), sizeof(PlayerData) * NUM_NATIONS);
        // Write other section
        file.write(reinterpret_cast<const char*>(&other_), sizeof(OtherData));
        // Write colonies
        if (!dosColonies.empty()) {
            file.write(reinterpret_cast<const char*>(dosColonies.data()), sizeof(DosColonyData) * dosColonies.size());
        }
        // Write units
        if (!dosUnits.empty()) {
            file.write(reinterpret_cast<const char*>(dosUnits.data()), sizeof(DosUnitData) * dosUnits.size());
        }
        // Write nations
        file.write(reinterpret_cast<const char*>(dosNations.data()), sizeof(DosNationData) * NUM_NATIONS);
        // Write tribes
        if (!dosTribes.empty()) {
            file.write(reinterpret_cast<const char*>(dosTribes.data()), sizeof(DosTribeData) * dosTribes.size());
        }
        // Write Indian relations
        file.write(reinterpret_cast<const char*>(dosRelations.data()), sizeof(DosIndianRelationsData) * NUM_INDIAN_NATIONS);
        // Write stuff section
        file.write(reinterpret_cast<const char*>(&stuff_), sizeof(StuffData));
        // Write map dynamically according to map_.width x map_.height
        for (int l = 0; l < 4; ++l) {
            file.write(reinterpret_cast<const char*>(map_.layer[l].data()),
                       static_cast<std::streamsize>(map_.layer[l].size()));
        }
        // Write tail section
        file.write(reinterpret_cast<const char*>(&tail_), sizeof(TailData));
        // Write trade routes
        file.write(reinterpret_cast<const char*>(dosRoutes.data()), sizeof(TradeRouteData) * MAX_TRADE_ROUTES);
        // Hybrid strategy: append "VCRYEXT\0" trailer only when non-default extensions are active
        if (!extensions_.isDefault()) {
            const auto trailer = serializeExtensionsTrailer(extensions_);
            file.write(reinterpret_cast<const char*>(trailer.data()),
                       static_cast<std::streamsize>(trailer.size()));
        }
        file.flush();
        if (!file.good()) {
            file.close();
            std::error_code ec;
            std::filesystem::remove(tmpPath, ec);
            return false;
        }
    }

    std::error_code ec;
    std::filesystem::rename(tmpPath, path, ec);
    if (ec) {
        std::filesystem::remove(tmpPath, ec);
        return false;
    }

    return true;
}

bool SaveGame::saveVsv(const std::string& path) const {
    if (path.empty()) {
        return false;
    }
    if (colonies_.size() > MAX_VSV_COLONIES ||
        units_.size() > MAX_VSV_UNITS ||
        tribes_.size() > MAX_VSV_TRIBES ||
        header_.tradeRouteCount > MAX_TRADE_ROUTES) {
        return false;
    }
    for (const auto& [k, _] : extensions_.customBoolOptions) {
        if (k.size() > 0xFFFFu) {
            return false;
        }
    }
    for (const auto& [k, _] : extensions_.customIntOptions) {
        if (k.size() > 0xFFFFu) {
            return false;
        }
    }
    if (map_.width < MIN_MAP_WIDTH || map_.height < MIN_MAP_HEIGHT ||
        map_.width > MAX_VSV_MAP_WIDTH || map_.height > MAX_VSV_MAP_HEIGHT) {
        return false;
    }
    const size_t expectedLayerSize = static_cast<size_t>(map_.width) * static_cast<size_t>(map_.height);
    for (int l = 0; l < 4; ++l) {
        if (map_.layer[l].size() != expectedLayerSize) {
            return false;
        }
    }

    SaveGameHeader headerCopy = header_;
    if (std::strncmp(headerCopy.signature, "COLONIZE", 8) != 0) {
        std::memset(headerCopy.signature, 0, sizeof(headerCopy.signature));
        std::memcpy(headerCopy.signature, "COLONIZE", 8);
    }
    headerCopy.colonyCount = static_cast<uint16_t>(std::min<size_t>(colonies_.size(), 65535u));
    headerCopy.unitCount = static_cast<uint16_t>(std::min<size_t>(units_.size(), 65535u));
    headerCopy.tribeCount = static_cast<uint16_t>(std::min<size_t>(tribes_.size(), 65535u));
    headerCopy.mapSizeX = static_cast<uint16_t>(map_.width);
    headerCopy.mapSizeY = static_cast<uint16_t>(map_.height);

    SaveExtensions extCopy = extensions_;
    const bool isSavIncompatible =
        extCopy.classicSavIncompatible ||
        !extCopy.isDefault() ||
        colonies_.size() > static_cast<size_t>(MAX_COLONIES) ||
        units_.size() > static_cast<size_t>(MAX_UNITS) ||
        tribes_.size() > static_cast<size_t>(MAX_TRIBES) ||
        map_.width < MIN_MAP_WIDTH || map_.height < MIN_MAP_HEIGHT ||
        map_.width > MAX_MAP_WIDTH || map_.height > MAX_MAP_HEIGHT;
    extCopy.classicSavIncompatible = isSavIncompatible;
    extCopy.hasExtensionBlock = !extCopy.isDefault();
    const std::vector<uint8_t> extPayload = serializeExtensionsPayload(extCopy);

    std::vector<uint8_t> payload;
    payload.reserve(
        sizeof(SaveGameHeader) +
        sizeof(PlayerData) * NUM_NATIONS +
        sizeof(OtherData) +
        sizeof(uint32_t) + sizeof(ColonyData) * colonies_.size() +
        sizeof(uint32_t) + sizeof(UnitData) * units_.size() +
        sizeof(NationData) * NUM_NATIONS +
        sizeof(uint32_t) + sizeof(TribeData) * tribes_.size() +
        sizeof(IndianRelationsData) * NUM_INDIAN_NATIONS +
        sizeof(StuffData) +
        sizeof(uint32_t) * 2 + expectedLayerSize * 4 +
        sizeof(TailData) +
        sizeof(uint32_t) + sizeof(TradeRouteData) * MAX_TRADE_ROUTES +
        sizeof(uint32_t) + extPayload.size());

    appendBytes(payload, &headerCopy, sizeof(SaveGameHeader));
    appendBytes(payload, players_.data(), sizeof(PlayerData) * NUM_NATIONS);
    appendBytes(payload, &other_, sizeof(OtherData));

    writeU32LE(payload, static_cast<uint32_t>(colonies_.size()));
    if (!colonies_.empty()) {
        appendBytes(payload, colonies_.data(), sizeof(ColonyData) * colonies_.size());
    }

    writeU32LE(payload, static_cast<uint32_t>(units_.size()));
    if (!units_.empty()) {
        appendBytes(payload, units_.data(), sizeof(UnitData) * units_.size());
    }

    appendBytes(payload, nations_.data(), sizeof(NationData) * NUM_NATIONS);

    writeU32LE(payload, static_cast<uint32_t>(tribes_.size()));
    if (!tribes_.empty()) {
        appendBytes(payload, tribes_.data(), sizeof(TribeData) * tribes_.size());
    }

    appendBytes(payload, indianRelations_.data(), sizeof(IndianRelationsData) * NUM_INDIAN_NATIONS);
    appendBytes(payload, &stuff_, sizeof(StuffData));

    writeU32LE(payload, static_cast<uint32_t>(map_.width));
    writeU32LE(payload, static_cast<uint32_t>(map_.height));
    for (int l = 0; l < 4; ++l) {
        appendBytes(payload, map_.layer[l].data(), map_.layer[l].size());
    }

    appendBytes(payload, &tail_, sizeof(TailData));
    writeU32LE(payload, static_cast<uint32_t>(MAX_TRADE_ROUTES));
    appendBytes(payload, tradeRoutes_.data(), sizeof(TradeRouteData) * MAX_TRADE_ROUTES);

    writeU32LE(payload, static_cast<uint32_t>(extPayload.size()));
    appendBytes(payload, extPayload.data(), extPayload.size());

    std::vector<uint8_t> out;
    out.reserve(20 + payload.size());
    out.insert(out.end(), kVsvMagic, kVsvMagic + 8);
    writeU16LE(out, kVsvVersion);
    writeU16LE(out, isSavIncompatible ? kVsvFlagClassicSavIncompatible : 0);
    writeU32LE(out, static_cast<uint32_t>(payload.size()));
    writeU32LE(out, crc32(payload.data(), payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());

    return writeBufferAtomically(path, out);
}

bool SaveGame::isValid() const {
    return std::strncmp(header_.signature, "COLONIZE", 8) == 0;
}

int SaveGame::findHumanPlayer() const {
    for (int i = 0; i < NUM_NATIONS; ++i) {
        if (players_[i].control == static_cast<uint8_t>(PlayerControl::Human)) {
            return i;
        }
    }
    return -1;
}

const ColonyData* SaveGame::getColony(int index) const {
    if (index >= 0 && index < static_cast<int>(colonies_.size())) {
        return &colonies_[index];
    }
    return nullptr;
}

ColonyData* SaveGame::getColony(int index) {
    if (index >= 0 && index < static_cast<int>(colonies_.size())) {
        return &colonies_[index];
    }
    return nullptr;
}

const UnitData* SaveGame::getUnit(int index) const {
    if (index >= 0 && index < static_cast<int>(units_.size())) {
        return &units_[index];
    }
    return nullptr;
}

UnitData* SaveGame::getUnit(int index) {
    if (index >= 0 && index < static_cast<int>(units_.size())) {
        return &units_[index];
    }
    return nullptr;
}

MapTile SaveGame::getTile(int layer, int x, int y) const {
    return map_.get(layer, x, y);
}

void SaveGame::setTile(int layer, int x, int y, MapTile tile) {
    map_.set(layer, x, y, tile);
}

} // namespace Colonize
