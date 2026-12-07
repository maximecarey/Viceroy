#include "colonize/Animation.h"
#include <algorithm>

namespace Colonize {

namespace {

// Helper to parse an integer from a string, with default value
int parseInt(const std::string& str, int defaultValue = 0) {
    if (str.empty()) return defaultValue;
    try {
        return std::stoi(str);
    } catch (...) {
        return defaultValue;
    }
}

} // anonymous namespace

bool Animation::load(const std::string& filepath) {
    TextParser parser;
    TextFile file = parser.parseFile(filepath);
    
    if (file.getEntries().empty()) {
        return false;
    }
    
    return loadFromTextFile(file);
}

bool Animation::loadFromTextFile(const TextFile& file) {
    // Reset state
    type_ = AnimationType::Unknown;
    sequences_.clear();
    credits_.clear();
    woodcuts_.clear();
    message_.clear();
    
    // Check which entries exist to determine animation type
    bool hasOpening = file.hasEntry("OPENING");
    bool hasClosing = file.hasEntry("CLOSING");
    bool hasCredits = file.hasEntry("CREDITS");
    bool hasWoodcut = file.hasEntry("WOODCUT");
    
    if (hasOpening || hasCredits) {
        type_ = AnimationType::Opening;
    } else if (hasClosing) {
        type_ = AnimationType::Closing;
    } else if (hasWoodcut) {
        type_ = AnimationType::Woodcut;
    }
    
    // Parse credits if present
    if (auto* entry = file.getEntry("CREDITS")) {
        parseCreditsEntry(*entry);
    }
    
    // Parse opening sequence if present
    if (auto* entry = file.getEntry("OPENING")) {
        parseSequenceEntry(*entry, false);
    }
    
    // Parse closing sequence if present
    if (auto* entry = file.getEntry("CLOSING")) {
        parseSequenceEntry(*entry, true);
    }
    
    // Parse woodcut entries if present
    if (auto* entry = file.getEntry("WOODCUT")) {
        parseWoodcutEntry(*entry);
    }
    
    // Parse messages if present
    if (auto* entry = file.getEntry("MESSAGES")) {
        parseMessagesEntry(*entry);
    }
    
    return type_ != AnimationType::Unknown;
}

void Animation::parseCreditsEntry(const TextEntry& entry) {
    // Credits format: start_frame, end_frame, series, sprite
    for (const auto& row : entry.tableRows) {
        if (row.size() >= 4) {
            CreditEntry credit;
            credit.startFrame = parseInt(row[0]);
            credit.endFrame = parseInt(row[1]);
            credit.series = parseInt(row[2]);
            credit.sprite = parseInt(row[3]);
            credits_.push_back(credit);
        }
    }
}

void Animation::parseSequenceEntry(const TextEntry& entry, bool /*isClosing*/) {
    // Sequence format: Series, Frame, Repeats, BaseX[, Delay]
    for (const auto& row : entry.tableRows) {
        if (row.size() >= 4) {
            AnimationSequence seq;
            seq.series = parseInt(row[0]);
            seq.frame = parseInt(row[1]);
            seq.repeats = parseInt(row[2]);
            seq.baseX = parseInt(row[3]);
            seq.delay = (row.size() >= 5) ? parseInt(row[4]) : 0;
            
            // -1 series indicates end of sequence
            if (seq.series == -1) {
                continue;
            }
            
            sequences_.push_back(seq);
        }
    }
}

void Animation::parseWoodcutEntry(const TextEntry& entry) {
    // Woodcut entries are just text descriptions, one per line
    for (const auto& line : entry.lines) {
        std::string text = line.getPlainText();
        if (!text.empty()) {
            woodcuts_.push_back(text);
        }
    }
}

void Animation::parseMessagesEntry(const TextEntry& entry) {
    // Messages entry - just take the first non-empty line
    for (const auto& line : entry.lines) {
        std::string text = line.getPlainText();
        if (!text.empty()) {
            message_ = text;
            break;
        }
    }
}

std::vector<int> Animation::getRequiredSeries() const {
    std::vector<int> series;
    
    // Collect all unique series numbers from sequences
    for (const auto& seq : sequences_) {
        if (seq.series >= 0 && 
            std::find(series.begin(), series.end(), seq.series) == series.end()) {
            series.push_back(seq.series);
        }
    }
    
    // Collect all unique series numbers from credits
    for (const auto& credit : credits_) {
        if (credit.series >= 0 && 
            std::find(series.begin(), series.end(), credit.series) == series.end()) {
            series.push_back(credit.series);
        }
    }
    
    std::sort(series.begin(), series.end());
    return series;
}

} // namespace Colonize
