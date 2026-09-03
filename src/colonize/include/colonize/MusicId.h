#pragma once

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

enum class MusicId : uint8_t {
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

    // Indian Tunes (0x31..0x34)
    IndianVictory             = 0x31, // 49
    Natives                   = 0x32, // 50
    Tenochtitlan              = 0x33, // 51
    PizarroAtCuzco            = 0x34, // 52

    // Cutscene & Cinematic Themes
    OpeningVoyage             = 0x3e, // 62: Opening transatlantic voyage
    WoodcutFanfare            = 0x3f, // 63: Discovery woodcut fanfare
    VictoryCelebration        = 0x4d, // 77: Revolution won closing celebration
    KingAudience              = 0x54, // 84: Audience with the Crown King
    TeaPartyBoycott           = 0x56, // 86: Boston Tea Party boycott fanfare
    DeclarationSignature      = 0x57, // 87: Signing Declaration of Independence
    ContinentalCongress       = 0x58, // 88: Founding Father elected
    DefeatLoss                = 0x5c, // 92: Colony fall / Defeat dirge

    // National Anthems
    EnglishAnthem             = 0x52, // 82: "God Save the King"
    FrenchAnthem              = 0x53, // 83: French National Anthem
    SpanishAnthem             = 0x55, // 85: Spanish Royal March
    DutchAnthem               = 0x5b  // 91: "Wilhelmus"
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
        case MusicId::WoodcutFanfare: return "Woodcut Fanfare";
        case MusicId::VictoryCelebration: return "Victory Celebration";
        case MusicId::KingAudience: return "King Audience";
        case MusicId::TeaPartyBoycott: return "Tea Party Boycott";
        case MusicId::DeclarationSignature: return "Declaration Signature";
        case MusicId::ContinentalCongress: return "Continental Congress";
        case MusicId::DefeatLoss: return "Defeat & Loss";

        case MusicId::EnglishAnthem: return "English Anthem";
        case MusicId::FrenchAnthem: return "French Anthem";
        case MusicId::SpanishAnthem: return "Spanish Anthem";
        case MusicId::DutchAnthem: return "Dutch Anthem";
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
        case MusicId::WoodcutFanfare:
        case MusicId::VictoryCelebration:
        case MusicId::KingAudience:
        case MusicId::TeaPartyBoycott:
        case MusicId::DeclarationSignature:
        case MusicId::ContinentalCongress:
        case MusicId::DefeatLoss:
            return MusicCategory::Cutscene;

        case MusicId::EnglishAnthem:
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

        case MusicId::OpeningVoyage: return "Opening transatlantic voyage theme";
        case MusicId::WoodcutFanfare: return "Discovery and achievement woodcut fanfare";
        case MusicId::VictoryCelebration: return "Independence achieved closing celebration";
        case MusicId::KingAudience: return "Baroque courtly chamber music for royal audience";
        case MusicId::TeaPartyBoycott: return "Boston Tea Party boycott rebellion fanfare";
        case MusicId::DeclarationSignature: return "Declaration of Independence signature fanfare";
        case MusicId::ContinentalCongress: return "Founding Father joined Congress fanfare";
        case MusicId::DefeatLoss: return "Defeat & colony destruction dirge";

        case MusicId::EnglishAnthem: return "English National Anthem (God Save the King)";
        case MusicId::FrenchAnthem: return "French National Anthem";
        case MusicId::SpanishAnthem: return "Spanish Royal March (Marcha Real)";
        case MusicId::DutchAnthem: return "Dutch National Anthem (Wilhelmus van Nassouwe)";

        default: return "Unknown Music Track";
    }
}

} // namespace Colonize
