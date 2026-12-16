#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <optional>
#include <variant>
#include <memory>
#include <functional>

namespace Colonize {

/**
 * Represents a text span with optional formatting.
 * Text enclosed in {} is emphasized/bold.
 * Text with ~ before a character indicates a hotkey.
 */
struct TextSpan {
    std::string text;
    bool emphasized = false;  // Was enclosed in {}
    char hotkey = '\0';       // Character after ~ if present
};

/**
 * Represents a parsed text line with formatting information.
 */
struct FormattedText {
    std::vector<TextSpan> spans;
    bool centered = false;     // Line started with ^
    bool newParagraph = false; // Line started with ^^
    bool underscore = false;   // Line is just _ (spacing)
    
    // Get the plain text without formatting
    std::string getPlainText() const;
    
    // Get the full text preserving emphasis markers
    std::string getFormattedText() const;
};

/**
 * Placeholder types that can appear in text strings.
 * Format: %TYPE[INDEX] where INDEX is optional
 */
enum class PlaceholderType {
    String,     // %STRING0, %STRING1, etc.
    Number,     // %NUMBER0, %NUMBER1, etc.
    Hex,        // %HEX0, %HEX1, etc.
    Country,    // %COUNTRY
    Year,       // %YEAR
    Fs          // %Fs (foreign string?)
};

struct Placeholder {
    PlaceholderType type = PlaceholderType::String;
    int index = 0;
    std::string suffix;  // Text after the number (e.g., "gold" in "%NUMBER0 gold")
};

/**
 * Merge strategy for an entry in an overlay (*.EXT) file.
 */
enum class EntryMergeMode {
    Default,   // Normal base entry, or new/replace entry in overlay
    Override,  // @OVERRIDE: replace matching base entry in place (or add if absent)
    Inherit    // @INHERIT: preserve matching base entry and apply additions/patches
};

/**
 * Ordered mutation operation recorded within an @INHERIT overlay entry.
 */
enum class PatchOperation {
    Append,
    InsertAt,
    InsertBefore,
    InsertAfter,
    Replace,
    Remove
};

/**
 * UI properties that can be set for a dialog/entry.
 */
struct UIProperties {
    std::optional<int> width;
    std::optional<int> x;
    std::optional<int> y;
    std::optional<int> defaultOption;  // 1-indexed
    std::optional<std::string> defaultText;  // For @default=text
    bool smallFont = false;
    bool checkbox = false;
    bool hasOptions = false;

    std::optional<std::string> advisor;    // @advisor=naval|military|economic|exploration|religious|colony|none
    std::optional<std::string> portrait;   // @portrait=MSS5.SS | @portrait=none
    std::optional<bool> smallFontOverride; // Explicit @smallfont or @smallfont=true|false
    std::optional<bool> checkboxOverride;  // Explicit @checkbox or @checkbox=true|false
};

enum class OptionControlType {
    Default,
    Checkbox,
    Dropdown,
    Input,
    DirectoryInput,
    FileInput
};

struct TextOption {
    FormattedText text;
    std::string rawText;
    int indentLevel = 0;
    std::string id;                       // @id=...
    std::string action;                   // @action=...
    std::string dialog;                   // @dialog=...
    OptionControlType controlType = OptionControlType::Default; // @type=default|checkbox|dropdown|input|dir|file
    std::vector<std::string> choices;     // @choices=A|B|C (for dropdown options)
    std::optional<size_t> baseOrdinal;    // Preserves classic positional index across @INHERIT

    std::string getPlainText() const { return text.getPlainText(); }
};

struct EntryPatchOp {
    enum class TargetKind { Auto, Line, Option, TableRow };
    PatchOperation op = PatchOperation::Append;
    TargetKind kind = TargetKind::Auto;
    std::string target;            // 0-based index, @id, normalized plain text, or CSV col-0 key
    int groupId = 0;               // Consecutive items under one @before/@after/@insert share groupId
    std::optional<FormattedText> line;
    std::optional<TextOption> option;
    std::optional<std::vector<std::string>> tableRow;
    std::string rawLine;           // Original line text (for checkbox shorthand promotion)
    std::string pendingId;         // Preceding @id= if line is promoted to option
    std::string pendingAction;     // Preceding @action=
    std::string pendingDialog;     // Preceding @dialog=
    std::optional<OptionControlType> pendingControlType;
    std::vector<std::string> pendingChoices;
};

/**
 * Represents a single entry in a text file.
 * An entry starts with @NAME and contains text until the next @NAME or EOF.
 */
struct TextEntry {
    std::string name;
    std::string label;  // Label from @; comment before this entry
    UIProperties ui;
    std::vector<FormattedText> lines;
    std::vector<TextOption> options;  // Options listed after main text
    
    // For table-style entries (CSV data)
    bool isTable = false;
    std::vector<std::vector<std::string>> tableRows;

    // Extension overlay metadata
    EntryMergeMode mergeMode = EntryMergeMode::Default;
    std::vector<EntryPatchOp> patchOps;
    bool hasExplicitLines = false;
    
    // Get all placeholders used in this entry
    std::vector<Placeholder> getPlaceholders() const;
    
    // Format the entry text with provided values
    std::string format(const std::unordered_map<std::string, std::string>& values) const;
};

/**
 * Represents a parsed text file containing multiple entries.
 */
class TextFile {
public:
    TextFile() = default;
    
    // Get an entry by name (without @)
    const TextEntry* getEntry(const std::string& name) const;
    TextEntry* getEntry(const std::string& name);
    
    // Get all entries
    const std::vector<TextEntry>& getEntries() const { return entries_; }
    
    // Get all entry names
    std::vector<std::string> getEntryNames() const;
    
    // Check if an entry exists
    bool hasEntry(const std::string& name) const;
    
    // Add an entry (replaces in place if name already exists)
    void addEntry(TextEntry entry);

    // Merge a single overlay entry (handling @OVERRIDE, @INHERIT, or new entries)
    void mergeEntry(TextEntry overlayEntry);

    // Merge all entries from a parsed overlay file into this TextFile
    void mergeFrom(const TextFile& overlay);
    
    // Get entries by prefix (e.g., "FATHER" returns FATHER0, FATHER1, etc.)
    std::vector<const TextEntry*> getEntriesByPrefix(const std::string& prefix) const;

private:
    std::vector<TextEntry> entries_;
    std::unordered_map<std::string, size_t> entryIndex_;
};

/**
 * Parser for Colonization text files.
 * Handles the custom format with @ entries, directives, and formatting.
 */
class TextParser {
public:
    TextParser() = default;
    
    /**
     * Parse a text file from a string.
     * @param content The file content to parse.
     * @return The parsed TextFile structure.
     */
    TextFile parse(const std::string& content) const;
    
    /**
     * Parse a text file from disk.
     * @param path Path to the file.
     * @return The parsed TextFile structure, or empty on error.
     */
    TextFile parseFile(const std::string& path) const;

    /**
     * Return the companion .EXT overlay path for a base text file path (<basePath>.EXT).
     */
    static std::string companionExtPath(const std::string& basePath);

    /**
     * Parse a base text file and merge existing overlay files in order.
     * Returns empty TextFile if basePath cannot be opened or is empty.
     */
    TextFile parseFileWithOverlays(const std::string& basePath,
                                   const std::vector<std::string>& overlayPaths) const;

    /**
     * Parse a base text file and merge its companion <basePath>.EXT file if present.
     */
    TextFile parseFileWithCompanionExt(const std::string& basePath) const;
    
    /**
     * Parse a single line of formatted text.
     * @param line The line to parse.
     * @return The parsed FormattedText structure.
     */
    static FormattedText parseFormattedLine(const std::string& line);
    
    /**
     * Parse placeholders from a text string.
     * @param text The text to scan for placeholders.
     * @return Vector of found placeholders.
     */
    static std::vector<Placeholder> parsePlaceholders(const std::string& text);
    
    /**
     * Parse a CSV-style table row.
     * @param line The line to parse.
     * @return Vector of column values.
     */
    static std::vector<std::string> parseTableRow(const std::string& line);
    
    /**
     * Check if a line looks like table data (has commas and numbers).
     * @param line The line to check.
     * @return True if the line appears to be table data.
     */
    static bool isTableRow(const std::string& line);

    static std::string trim(const std::string& str);
    static bool startsWith(const std::string& str, const std::string& prefix);
    
private:
    struct ParseState {
        std::string currentLabel;
        TextEntry* currentEntry = nullptr;
        bool inOptions = false;
        bool sawEmptyLine = false;  // Track if we've seen an empty line after content
        bool inEmphasis = false;    // Carry {} emphasis across continuation lines
        bool terminated = false;

        // Pending option metadata (preceding @id=, @action=, @dialog=, @type=, @choices=)
        std::string pendingOptionId;
        std::string pendingOptionAction;
        std::string pendingOptionDialog;
        std::optional<OptionControlType> pendingOptionControlType;
        std::vector<std::string> pendingOptionChoices;
        std::optional<TextEntry> activeEntry;

        // Active @INHERIT patch cursor state
        PatchOperation pendingPatchOp = PatchOperation::Append;
        std::string pendingPatchTarget;
        int patchGroupId = 0;

        void resetEntryState() {
            inOptions = false;
            sawEmptyLine = false;
            inEmphasis = false;
            pendingOptionId.clear();
            pendingOptionAction.clear();
            pendingOptionDialog.clear();
            pendingOptionControlType.reset();
            pendingOptionChoices.clear();
            pendingPatchOp = PatchOperation::Append;
            pendingPatchTarget.clear();
            patchGroupId = 0;
        }
    };
    
    static FormattedText parseFormattedLine(const std::string& line, bool& inEmphasis);
    void flushActiveEntry(ParseState& state, TextFile& file) const;
    void parseLine(const std::string& line, ParseState& state, TextFile& file) const;
    void parseDirective(const std::string& directive, ParseState& state) const;
};

/**
 * Utility functions for working with parsed text.
 */
namespace TextUtils {
    /**
     * Replace placeholders in text with provided values.
     * @param text The text containing placeholders.
     * @param stringValues Map of index to string values for %STRING.
     * @param numberValues Map of index to number values for %NUMBER.
     * @param country Country name for %COUNTRY.
     * @param year Year value for %YEAR.
     * @return The formatted string.
     */
    std::string formatText(
        const std::string& text,
        const std::unordered_map<int, std::string>& stringValues = {},
        const std::unordered_map<int, int>& numberValues = {},
        const std::string& country = "",
        int year = 0
    );
    
    /**
     * Strip all formatting from text (remove {}, ~, ^, etc.).
     * @param text The formatted text.
     * @return Plain text without formatting markers.
     */
    std::string stripFormatting(const std::string& text);
    
    /**
     * Extract the hotkey character from a text string.
     * @param text Text potentially containing ~X for hotkey.
     * @return The hotkey character, or '\0' if none found.
     */
    char extractHotkey(const std::string& text);
}

} // namespace Colonize
