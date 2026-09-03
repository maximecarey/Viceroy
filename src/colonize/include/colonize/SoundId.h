#pragma once

#include <cstdint>
#include <cstddef>

namespace Colonize {

constexpr size_t SOUND_COUNT = 35;

enum class SoundId : uint8_t {
    // 0..4 (Viewer 01..05): War drum beat with 5 distance levels (loudest to quietest)
    WarDrumLoudest         = 0,
    WarDrumClose           = 1,
    WarDrumMedium          = 2,
    WarDrumFar             = 3,
    WarDrumDistant         = 4,

    // 5..7 (Viewer 06..08): Native attack war cries
    NativeAttackDragoon    = 5, // Played in Native vs Dragoon combat (paired with sfx 14)
    NativeAttackRaid       = 6, // Standalone Native raid attack cry
    NativeAttackCavalry    = 7, // Native vs Cavalry attack cry (paired with sfx 8)

    // 8 (Viewer 09): Horse steps / cavalry charge movement
    CavalryGallop          = 8,

    // 9 (Viewer 10): Boston Tea Party / Goods boycott protest (cargo dumped with cheers)
    GoodsBoycottTeaParty   = 9,

    // 10 (Viewer 11): Naval battle (cannons firing and swords clashing)
    NavalCombat            = 10,

    // 11 (Viewer 12): Native ambush war cry (paired with musket fire 32)
    NativeAttackAmbush     = 11,

    // 12 (Viewer 13): Wagon train / creaking wagon wheels
    WagonTrain             = 12,

    // 13 (Viewer 14): Colony founded / established fanfare
    ColonyFounded          = 13,

    // 14 (Viewer 15): Dragoon / cavalry attack with gunfire
    DragoonAttackGunfire   = 14,

    // 15 (Viewer 16): People cheering and clapping (Sons of Liberty 50%/100% celebration)
    SonsOfLibertyCheering  = 15,

    // 16 (Viewer 17): Ship sinking / bubbling water (SHIPSUNK event)
    ShipSinking            = 16,

    // 17 (Viewer 18): Gunfire missing target / bullet ricochet (land combat miss)
    GunfireRicochetLand    = 17,

    // 18 (Viewer 19): Cannonball splashing into ocean (naval combat miss)
    CannonballWaterSplash  = 18,

    // 19 (Viewer 20): Fire / colony or native village burning down (INDIANBURN event)
    ColonyBurning          = 19,

    // 20 (Viewer 21): Unit perishing / casualty death cry (unit destroyed)
    UnitPerishing          = 20,

    // 21 (Viewer 22): Musket arming reload (arming colonist into soldier/dragoon)
    WeaponReload           = 21,

    // 22 (Viewer 23): Infantry musket volley (multiple gunshots in combat)
    MusketVolley           = 22,

    // 23..24 (Viewer 24..25): Field artillery / small cannon (distance pair)
    SmallCannonClose       = 23,
    SmallCannonDistant     = 24,

    // 25..26 (Viewer 26..27): Heavy fortress cannon / coastal gun (distance pair)
    HeavyCannonClose       = 25,
    HeavyCannonDistant     = 26,

    // 27 (Viewer 28): Artillery bombardment (cannon fire with marching steps)
    ArtilleryBombardment   = 27,

    // 28 (Viewer 29): Ship damaged in battle (needs drydock repairs, SHIPDAMAGE event)
    ShipDamaged            = 28,

    // 29 (Viewer 30): Ship successfully evades attack (EVASIVE event)
    ShipEvades             = 29,

    // 30 (Viewer 31): Fort / naval duel cannon blast
    NavalCannonBlast       = 30,

    // 31 (Viewer 32): Musket single shot attack 1
    MusketShot1            = 31,

    // 32 (Viewer 33): Musket single shot attack 2
    MusketShot2            = 32,

    // 33 (Viewer 34): Settlement sacked / captured (cannon blast with destruction)
    ColonyCaptured         = 33,

    // 34 (Viewer 35): Settlement destroyed / razed to the ground
    ColonyDestroyed        = 34
};

inline const char* getSoundName(SoundId id) {
    switch (id) {
        case SoundId::WarDrumLoudest:         return "WarDrumLoudest";
        case SoundId::WarDrumClose:           return "WarDrumClose";
        case SoundId::WarDrumMedium:          return "WarDrumMedium";
        case SoundId::WarDrumFar:             return "WarDrumFar";
        case SoundId::WarDrumDistant:         return "WarDrumDistant";
        case SoundId::NativeAttackDragoon:    return "NativeAttackDragoon";
        case SoundId::NativeAttackRaid:       return "NativeAttackRaid";
        case SoundId::NativeAttackCavalry:    return "NativeAttackCavalry";
        case SoundId::CavalryGallop:          return "CavalryGallop";
        case SoundId::GoodsBoycottTeaParty:   return "GoodsBoycottTeaParty";
        case SoundId::NavalCombat:            return "NavalCombat";
        case SoundId::NativeAttackAmbush:     return "NativeAttackAmbush";
        case SoundId::WagonTrain:             return "WagonTrain";
        case SoundId::ColonyFounded:          return "ColonyFounded";
        case SoundId::DragoonAttackGunfire:   return "DragoonAttackGunfire";
        case SoundId::SonsOfLibertyCheering:  return "SonsOfLibertyCheering";
        case SoundId::ShipSinking:            return "ShipSinking";
        case SoundId::GunfireRicochetLand:    return "GunfireRicochetLand";
        case SoundId::CannonballWaterSplash:  return "CannonballWaterSplash";
        case SoundId::ColonyBurning:          return "ColonyBurning";
        case SoundId::UnitPerishing:          return "UnitPerishing";
        case SoundId::WeaponReload:           return "WeaponReload";
        case SoundId::MusketVolley:           return "MusketVolley";
        case SoundId::SmallCannonClose:       return "SmallCannonClose";
        case SoundId::SmallCannonDistant:     return "SmallCannonDistant";
        case SoundId::HeavyCannonClose:       return "HeavyCannonClose";
        case SoundId::HeavyCannonDistant:     return "HeavyCannonDistant";
        case SoundId::ArtilleryBombardment:   return "ArtilleryBombardment";
        case SoundId::ShipDamaged:            return "ShipDamaged";
        case SoundId::ShipEvades:             return "ShipEvades";
        case SoundId::NavalCannonBlast:       return "NavalCannonBlast";
        case SoundId::MusketShot1:            return "MusketShot1";
        case SoundId::MusketShot2:            return "MusketShot2";
        case SoundId::ColonyCaptured:         return "ColonyCaptured";
        case SoundId::ColonyDestroyed:        return "ColonyDestroyed";
        default:                              return "Unknown";
    }
}

inline const char* getSoundDescription(SoundId id) {
    switch (id) {
        case SoundId::WarDrumLoudest:         return "War drum beat (loudest / point-blank)";
        case SoundId::WarDrumClose:           return "War drum beat (close distance, -2 dB)";
        case SoundId::WarDrumMedium:          return "War drum beat (medium distance, -5 dB)";
        case SoundId::WarDrumFar:             return "War drum beat (far distance, -8 dB)";
        case SoundId::WarDrumDistant:         return "War drum beat (distant echo, -12 dB)";
        case SoundId::NativeAttackDragoon:    return "Native attack war cry (vs Dragoon / Cavalry)";
        case SoundId::NativeAttackRaid:       return "Native attack war cry (Raid / Village assault)";
        case SoundId::NativeAttackCavalry:    return "Native attack war cry (vs Scout / Cavalry movement)";
        case SoundId::CavalryGallop:          return "Horse steps / cavalry charge movement";
        case SoundId::GoodsBoycottTeaParty:   return "Boston Tea Party / Boycott protest (cargo dumped in sea with crowd cheers)";
        case SoundId::NavalCombat:            return "Naval battle (cannons firing and swords clashing)";
        case SoundId::NativeAttackAmbush:     return "Native ambush war cry (paired with musket fire)";
        case SoundId::WagonTrain:             return "Wagon train / creaking wagon wheels";
        case SoundId::ColonyFounded:          return "Colony founded / established fanfare";
        case SoundId::DragoonAttackGunfire:   return "Dragoon / cavalry attack with gunfire";
        case SoundId::SonsOfLibertyCheering:  return "People cheering and clapping (Sons of Liberty 50%/100% sentiment)";
        case SoundId::ShipSinking:            return "Ship sinking / bubbling water (SHIPSUNK event)";
        case SoundId::GunfireRicochetLand:    return "Gunfire missing target / bullet ricochet (land combat miss)";
        case SoundId::CannonballWaterSplash:  return "Cannonball splashing into ocean (naval combat miss)";
        case SoundId::ColonyBurning:          return "Fire / colony or village burning down (INDIANBURN event)";
        case SoundId::UnitPerishing:          return "Unit perishing / casualty death cry (unit destroyed)";
        case SoundId::WeaponReload:           return "Musket reload / arming colonist into soldier or dragoon";
        case SoundId::MusketVolley:           return "Multiple gunfire / infantry musket volley attack";
        case SoundId::SmallCannonClose:       return "Field artillery / small cannon blast (close)";
        case SoundId::SmallCannonDistant:     return "Field artillery / small cannon blast (distant)";
        case SoundId::HeavyCannonClose:       return "Heavy fortress / coastal cannon blast (close)";
        case SoundId::HeavyCannonDistant:     return "Heavy fortress / coastal cannon blast (distant)";
        case SoundId::ArtilleryBombardment:   return "Artillery bombardment (cannon fire with marching steps)";
        case SoundId::ShipDamaged:            return "Cannon blast when ship damaged (needs drydock repairs)";
        case SoundId::ShipEvades:             return "Cannon blast when ship successfully evades attack";
        case SoundId::NavalCannonBlast:       return "Fort / naval duel cannon blast";
        case SoundId::MusketShot1:            return "Musket single shot attack 1";
        case SoundId::MusketShot2:            return "Musket single shot attack 2";
        case SoundId::ColonyCaptured:         return "Settlement stormed and captured (CAPTURED event)";
        case SoundId::ColonyDestroyed:        return "Settlement razed to the ground (BURNED event)";
        default:                              return "Unknown Sound Effect";
    }
}

} // namespace Colonize
