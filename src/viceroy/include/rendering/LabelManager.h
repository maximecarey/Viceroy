#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include "colonize/TextParser.h"

namespace Viceroy {

/**
 * Manages UI labels from LABELS.TXT.
 * 
 * LABELS.TXT contains short UI strings organized by section:
 * - @INFO: Unit info panel labels (Moves:, Locat:, etc.)
 * - @MISC: Miscellaneous game labels (End of Turn, None, etc.)
 * - @ROUTE: Trade route editor labels
 * - @CMISC: Colony miscellaneous labels
 * - @CTITLE: Colony title labels
 * - @CMESSAGE: Colony message labels
 * - @EUROLABEL: Europe screen labels
 * 
 * Labels are accessed by section name and 0-based index.
 */
class LabelManager {
public:
    LabelManager() = default;
    
    /**
     * Load labels from a file path (typically LABELS.TXT).
     * @param path Path to the labels file.
     * @return True if loaded successfully.
     */
    bool loadFromFile(const std::string& path);
    
    /**
     * Load labels from an already-parsed text file.
     * @param textFile The parsed text file.
     */
    void loadFromTextFile(const Colonize::TextFile& textFile);
    
    /**
     * Get a label by section and index.
     * @param section The section name (without @, e.g., "MISC").
     * @param index 0-based index within the section.
     * @return The label text, or empty string if not found.
     */
    std::string getLabel(const std::string& section, size_t index) const;
    
    /**
     * Get all labels in a section.
     * @param section The section name (without @).
     * @return Vector of all labels in the section.
     */
    std::vector<std::string> getSection(const std::string& section) const;
    
    /**
     * Check if a section exists.
     * @param section The section name (without @).
     * @return True if the section exists.
     */
    bool hasSection(const std::string& section) const;
    
    /**
     * Get the number of labels in a section.
     * @param section The section name (without @).
     * @return Number of labels, or 0 if section doesn't exist.
     */
    size_t getSectionSize(const std::string& section) const;
    
    /**
     * Get all available section names.
     * @return Vector of section names.
     */
    std::vector<std::string> getSectionNames() const;
    
    // ========================================================================
    // Convenience accessors for common labels
    // ========================================================================
    
    // @INFO labels (unit info panel)
    std::string getInfoLabel(size_t index) const { return getLabel("INFO", index); }
    
    // @MISC labels (miscellaneous)
    std::string getMiscLabel(size_t index) const { return getLabel("MISC", index); }
    
    // @ROUTE labels (trade route editor)
    std::string getRouteLabel(size_t index) const { return getLabel("ROUTE", index); }
    
    // @CMISC labels (colony misc)
    std::string getColonyMiscLabel(size_t index) const { return getLabel("CMISC", index); }
    
    // @CTITLE labels (colony titles)
    std::string getColonyTitleLabel(size_t index) const { return getLabel("CTITLE", index); }
    
    // @CMESSAGE labels (colony messages)
    std::string getColonyMessageLabel(size_t index) const { return getLabel("CMESSAGE", index); }
    
    // @EUROLABEL labels (Europe screen)
    std::string getEuropeLabel(size_t index) const { return getLabel("EUROLABEL", index); }
    
    // ========================================================================
    // Named constants for common @MISC labels
    // ========================================================================
    
    // Article helpers
    std::string articleA() const { return getMiscLabel(0); }        // "a"
    std::string articleAn() const { return getMiscLabel(1); }       // "an"
    std::string endOfTurn() const { return getMiscLabel(2); }       // "End of Turn"
    std::string none() const { return getMiscLabel(3); }            // "None"
    std::string expert() const { return getMiscLabel(4); }          // "Expert"
    std::string noShipsInPort() const { return getMiscLabel(11); }  // "No Ships In Port"
    std::string loading() const { return getMiscLabel(23); }        // "Loading"
    
private:
    void parseSection(const Colonize::TextEntry& entry);
    
    // Section name -> list of labels
    std::unordered_map<std::string, std::vector<std::string>> _sections;
};

} // namespace Viceroy
