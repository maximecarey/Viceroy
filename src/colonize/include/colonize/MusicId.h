#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace Colonize {

enum class MusicCategory : uint8_t {
    None,
    General,
    Independence,
    Military,
    Indian,
    Cutscene,
    Anthem
};

enum class MusicId : uint16_t {
    None = 0,

    // General Jukebox Tunes (0x20..0x27, 0x38..0x3b)
    BirdSong                  = 0x20, // 32
    SmokyTune                 = 0x21, // 33
    Cornwall                  = 0x22, // 34
    ShadyGrove                = 0x23, // 35
    FiddlersDance             = 0x24, // 36
    JineTheCavalry            = 0x25, // 37
    JoeClark                  = 0x26, // 38
    LittleFiddle              = 0x27, // 39
    BonnyMorn                 = 0x38, // 56
    Hornpipe                  = 0x39, // 57
    HoleInTheWall             = 0x3a, // 58
    Nightingale               = 0x3b, // 59

    // Independence Tunes (0x28..0x2c)
    LoveForever               = 0x28, // 40
    YorkFusiliers             = 0x29, // 41
    WashingtonArtilleryMarch  = 0x2a, // 42
    RoadToBoston              = 0x2b, // 43
    IndependenceWay           = 0x2c, // 44

    // Military Tunes (0x2d..0x30)
    TheReveille               = 0x2d, // 45
    SuccessfulCampaign        = 0x2e, // 46
    MorellisLesson            = 0x2f, // 47
    ToArms                    = 0x30, // 48

    // Indian Tunes (0x31..0x33, 0x35)
    IndianVictory             = 0x31, // 49
    Natives                   = 0x32, // 50
    Tenochtitlan              = 0x33, // 51
    PizarroAtCuzco            = 0x35, // 53: Incan panpipes & Andean rhythm (@PICKINDIAN option 3)

    // Cutscenes, Event Themes & Discoveries (0x34, 0x36, 0x37, 0x3c..0x3f)
    OpeningVoyage             = 0x34, // 52: Opening transatlantic voyage intro theme (OPENING.EXE)
    TheFriarAndTheNun         = 0x36, // 54: Traditional 17th-century English country dance
    FountainOfYouth           = 0x37, // 55: Lost City Rumor / Fountain of Youth discovery theme
    HolyCityChime             = 0x3c, // 60: Lost City Holy Shrine / sacred ambient bells
    VictoryCelebration        = 0x3d, // 61: Revolution victory celebration (CLOSING.EXE)
    KingAudience              = 0x3e, // 62: Royal audience with the Crown King (TAXOPTIONS, KINGTAX)
    EnglishAnthem             = 0x3f, // 63: English Royal Fanfare ("God Save the King" solo French horn)

    // Full 4-Voice National Anthems (0x8020..0x8023) & Special Cues (0x8024..0x8025)
    EnglishNationalAnthem     = 0x8020, // Full 4-voice arrangement of "God Save the King"
    FrenchAnthem              = 0x8021, // French National Anthem ("La Marseillaise")
    SpanishAnthem             = 0x8022, // Spanish National Anthem ("Marcha Real")
    DutchAnthem               = 0x8023, // Dutch National Anthem ("Wilhelmus van Nassouwe")
    ChurchHymn                = 0x8024, // Sacred pipe organ church hymn
    DefeatLoss                = 0x8025  // Defeat / colony destruction dirge (solemn string adagio)
};

constexpr std::string_view getMusicName(MusicId id) {
    switch (id) {
        case MusicId::BirdSong: return "Bird Song";
        case MusicId::SmokyTune: return "Smoky Tune";
        case MusicId::Cornwall: return "Cornwall";
        case MusicId::ShadyGrove: return "Shady Grove";
        case MusicId::FiddlersDance: return "Fiddler's Dance";
        case MusicId::JineTheCavalry: return "Jine the Cavalry";
        case MusicId::JoeClark: return "Joe Clark";
        case MusicId::LittleFiddle: return "Little Fiddle";
        case MusicId::BonnyMorn: return "Bonny Morn";
        case MusicId::Hornpipe: return "Hornpipe";
        case MusicId::HoleInTheWall: return "Hole In The Wall";
        case MusicId::Nightingale: return "Nightingale";

        case MusicId::LoveForever: return "Love Forever";
        case MusicId::YorkFusiliers: return "York Fusiliers";
        case MusicId::WashingtonArtilleryMarch: return "Washington Artillery March";
        case MusicId::RoadToBoston: return "Road to Boston";
        case MusicId::IndependenceWay: return "Independence Way";

        case MusicId::TheReveille: return "The Reveille";
        case MusicId::SuccessfulCampaign: return "Successful Campaign";
        case MusicId::MorellisLesson: return "Morelli's Lesson";
        case MusicId::ToArms: return "To Arms";

        case MusicId::IndianVictory: return "Indian Victory";
        case MusicId::Natives: return "Natives";
        case MusicId::Tenochtitlan: return "Tenochtitlan";
        case MusicId::PizarroAtCuzco: return "Pizarro at Cuzco";

        case MusicId::OpeningVoyage: return "Opening Voyage";
        case MusicId::TheFriarAndTheNun: return "The Friar and the Nun";
        case MusicId::FountainOfYouth: return "The Fountain of Youth";
        case MusicId::HolyCityChime: return "Holy City Chime";
        case MusicId::VictoryCelebration: return "Victory Celebration";
        case MusicId::KingAudience: return "King Audience";
        case MusicId::EnglishAnthem: return "English Royal Fanfare";

        case MusicId::EnglishNationalAnthem: return "English National Anthem";
        case MusicId::FrenchAnthem: return "French National Anthem";
        case MusicId::SpanishAnthem: return "Spanish National Anthem";
        case MusicId::DutchAnthem: return "Dutch National Anthem";
        case MusicId::ChurchHymn: return "Church Hymn";
        case MusicId::DefeatLoss: return "Defeat & Loss";
        default: return "None";
    }
}

constexpr MusicCategory getMusicCategory(MusicId id) {
    switch (id) {
        case MusicId::BirdSong:
        case MusicId::SmokyTune:
        case MusicId::Cornwall:
        case MusicId::ShadyGrove:
        case MusicId::FiddlersDance:
        case MusicId::JineTheCavalry:
        case MusicId::JoeClark:
        case MusicId::LittleFiddle:
        case MusicId::BonnyMorn:
        case MusicId::Hornpipe:
        case MusicId::HoleInTheWall:
        case MusicId::Nightingale:
        case MusicId::TheFriarAndTheNun:
            return MusicCategory::General;

        case MusicId::LoveForever:
        case MusicId::YorkFusiliers:
        case MusicId::WashingtonArtilleryMarch:
        case MusicId::RoadToBoston:
        case MusicId::IndependenceWay:
            return MusicCategory::Independence;

        case MusicId::TheReveille:
        case MusicId::SuccessfulCampaign:
        case MusicId::MorellisLesson:
        case MusicId::ToArms:
            return MusicCategory::Military;

        case MusicId::IndianVictory:
        case MusicId::Natives:
        case MusicId::Tenochtitlan:
        case MusicId::PizarroAtCuzco:
            return MusicCategory::Indian;

        case MusicId::OpeningVoyage:
        case MusicId::FountainOfYouth:
        case MusicId::HolyCityChime:
        case MusicId::VictoryCelebration:
        case MusicId::KingAudience:
        case MusicId::ChurchHymn:
        case MusicId::DefeatLoss:
            return MusicCategory::Cutscene;

        case MusicId::EnglishAnthem:
        case MusicId::EnglishNationalAnthem:
        case MusicId::FrenchAnthem:
        case MusicId::SpanishAnthem:
        case MusicId::DutchAnthem:
            return MusicCategory::Anthem;

        default:
            return MusicCategory::None;
    }
}

constexpr std::string_view getMusicDescription(MusicId id) {
    switch (id) {
        case MusicId::BirdSong: return "Gentle pastoral colonial folk tune";
        case MusicId::SmokyTune: return "Appalachian folk fiddle style";
        case MusicId::Cornwall: return "Traditional English country folk";
        case MusicId::ShadyGrove: return "Traditional bluegrass / American folk melody";
        case MusicId::FiddlersDance: return "Lively colonial square dance / reel";
        case MusicId::JineTheCavalry: return "American frontier cavalry march";
        case MusicId::JoeClark: return "Old Joe Clark lively reel";
        case MusicId::LittleFiddle: return "Delicate colonial violin melody";
        case MusicId::BonnyMorn: return "Traditional Northumbrian pastoral tune";
        case MusicId::Hornpipe: return "Sailors hornpipe / sea shanty";
        case MusicId::HoleInTheWall: return "Purcell English country dance melody";
        case MusicId::Nightingale: return "Melodic colonial flute and harp tune";
        case MusicId::TheFriarAndTheNun: return "Traditional 17th-century Playford English country dance";

        case MusicId::LoveForever: return "Revolutionary War fife & drum melody";
        case MusicId::YorkFusiliers: return "March of the Royal Welch / York Fusiliers";
        case MusicId::WashingtonArtilleryMarch: return "Triumphant Continental brass march";
        case MusicId::RoadToBoston: return "Traditional fife and drum battle tune";
        case MusicId::IndependenceWay: return "Majestic colonial liberty anthem";

        case MusicId::TheReveille: return "Morning military trumpet call & snare march";
        case MusicId::SuccessfulCampaign: return "Energetic post-battle victory march";
        case MusicId::MorellisLesson: return "Classical military fife lesson";
        case MusicId::ToArms: return "Urgency muster call to colonial militia";

        case MusicId::IndianVictory: return "Ceremonial Native American victory drums & flute";
        case MusicId::Natives: return "Ambient indigenous tribal flute & percussion";
        case MusicId::Tenochtitlan: return "Mesoamerican Aztec rhythmic melody";
        case MusicId::PizarroAtCuzco: return "Incan panpipe & Andean rhythmic tune";

        case MusicId::OpeningVoyage: return "Opening transatlantic voyage intro theme";
        case MusicId::FountainOfYouth: return "Lost City Rumor / Fountain of Youth discovery tune";
        case MusicId::HolyCityChime: return "Sacred Indian holy shrine / burial mound chimes";
        case MusicId::VictoryCelebration: return "Independence achieved closing celebration parade";
        case MusicId::KingAudience: return "Baroque courtly chamber music for royal audience";
        case MusicId::ChurchHymn: return "Solemn sacred church hymn on pipe organ";
        case MusicId::DefeatLoss: return "Defeat & colony destruction solemn dirge";

        case MusicId::EnglishAnthem: return "English Royal Fanfare (\"God Save the King\" solo horn)";
        case MusicId::EnglishNationalAnthem: return "English National Anthem (\"God Save the King\" full)";
        case MusicId::FrenchAnthem: return "French National Anthem (\"La Marseillaise\")";
        case MusicId::SpanishAnthem: return "Spanish Royal March (\"Marcha Real\")";
        case MusicId::DutchAnthem: return "Dutch National Anthem (\"Wilhelmus van Nassouwe\")";

        default: return "Unknown Music Track";
    }
}

// ============================================================================
// Soundtrack Menu Jukebox Option Mappings (GAME.TXT dialogs)
// ============================================================================

// General Tunes in the order they appear in @PICKMUSIC (options 0..11)
inline constexpr std::array<MusicId, 12> kGeneralMusicTracks = {
    MusicId::BirdSong,       // 0: 0x20
    MusicId::SmokyTune,      // 1: 0x21
    MusicId::Cornwall,       // 2: 0x22
    MusicId::ShadyGrove,     // 3: 0x23
    MusicId::FiddlersDance,  // 4: 0x24
    MusicId::JineTheCavalry, // 5: 0x25
    MusicId::JoeClark,       // 6: 0x26
    MusicId::LittleFiddle,   // 7: 0x27
    MusicId::Hornpipe,       // 8: 0x39
    MusicId::BonnyMorn,      // 9: 0x38
    MusicId::HoleInTheWall,  // 10: 0x3A
    MusicId::Nightingale     // 11: 0x3B
};

// Independence Tunes in the order they appear in @PICKINDEPENDENCE (options 0..4)
inline constexpr std::array<MusicId, 5> kIndependenceMusicTracks = {
    MusicId::LoveForever,              // 0: 0x28
    MusicId::YorkFusiliers,            // 1: 0x29
    MusicId::WashingtonArtilleryMarch, // 2: 0x2A
    MusicId::RoadToBoston,             // 3: 0x2B
    MusicId::IndependenceWay           // 4: 0x2C
};

// Military Tunes in the order they appear in @PICKMILITARY (options 0..3)
inline constexpr std::array<MusicId, 4> kMilitaryMusicTracks = {
    MusicId::TheReveille,         // 0: 0x2D
    MusicId::SuccessfulCampaign,  // 1: 0x2E
    MusicId::MorellisLesson,      // 2: 0x2F
    MusicId::ToArms               // 3: 0x30
};

// Indian Tunes in the order they appear in @PICKINDIAN (options 0..3)
inline constexpr std::array<MusicId, 4> kIndianMusicTracks = {
    MusicId::IndianVictory,   // 0: 0x31
    MusicId::Natives,         // 1: 0x32
    MusicId::Tenochtitlan,    // 2: 0x33
    MusicId::PizarroAtCuzco   // 3: 0x35
};

} // namespace Colonize
