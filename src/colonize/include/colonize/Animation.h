#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <memory>
#include "TextParser.h"

namespace Colonize {

// Animation sequence entry
struct AnimationSequence {
    int series;      // Which sprite series to use
    int frame;       // Starting frame
    int repeats;     // Number of repeats (-1 = infinite)
    int baseX;       // Base X position
    int delay;       // Delay before showing (optional)
};

// Credit entry for opening animations
struct CreditEntry {
    int startFrame;
    int endFrame;
    int series;
    int sprite;
};

// Animation types
enum class AnimationType {
    Opening,    // Opening sequence with credits
    Closing,    // Closing sequence
    Woodcut,    // Woodcut still images
    Unknown
};

/**
 * Animation data loaded from text files (OPENING.TXT, CLOSING.TXT, WOODCUT.TXT).
 * Uses the TextParser to parse the animation definition files.
 */
class Animation {
public:
    Animation() = default;
    
    /**
     * Load animation data from a file.
     * @param filepath Path to the animation text file.
     * @return True if loading succeeded.
     */
    bool load(const std::string& filepath);
    
    /**
     * Load animation data from an already-parsed TextFile.
     * @param file The parsed text file.
     * @return True if loading succeeded.
     */
    bool loadFromTextFile(const TextFile& file);
    
    // Accessors
    AnimationType getType() const { return type_; }
    const std::vector<AnimationSequence>& getSequences() const { return sequences_; }
    const std::vector<CreditEntry>& getCredits() const { return credits_; }
    const std::vector<std::string>& getWoodcuts() const { return woodcuts_; }
    const std::string& getMessage() const { return message_; }
    
    // Helper to determine which sprites to load
    std::vector<int> getRequiredSeries() const;
    
    // Check if valid
    bool isValid() const { return type_ != AnimationType::Unknown; }

private:
    void parseCreditsEntry(const TextEntry& entry);
    void parseSequenceEntry(const TextEntry& entry, bool isClosing);
    void parseWoodcutEntry(const TextEntry& entry);
    void parseMessagesEntry(const TextEntry& entry);
    
    AnimationType type_ = AnimationType::Unknown;
    std::vector<AnimationSequence> sequences_;
    std::vector<CreditEntry> credits_;
    std::vector<std::string> woodcuts_;
    std::string message_;
};

} // namespace Colonize
