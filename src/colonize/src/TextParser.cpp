#include "colonize/TextParser.h"
#include <sstream>
#include <fstream>
#include <algorithm>
#include <cctype>
#include <regex>

namespace Colonize {

// ============================================================================
// FormattedText implementation
// ============================================================================

std::string FormattedText::getPlainText() const {
    std::string result;
    for (const auto& span : spans) {
        for (size_t i = 0; i < span.text.size(); ++i) {
            if (span.text[i] == '~' && i + 1 < span.text.size()) {
                continue;
            }
            result += span.text[i];
        }
    }
    return result;
}

std::string FormattedText::getFormattedText() const {
    std::string result;
    if (centered) result += "^";
    if (newParagraph) result += "^";
    
    for (const auto& span : spans) {
        if (span.emphasized) {
            result += "{" + span.text + "}";
        } else {
            result += span.text;
        }
    }
    return result;
}

// ============================================================================
// TextEntry implementation
// ============================================================================

std::vector<Placeholder> TextEntry::getPlaceholders() const {
    std::vector<Placeholder> result;
    for (const auto& line : lines) {
        std::string text = line.getPlainText();
        auto placeholders = TextParser::parsePlaceholders(text);
        result.insert(result.end(), placeholders.begin(), placeholders.end());
    }
    return result;
}

std::string TextEntry::format(const std::unordered_map<std::string, std::string>& values) const {
    std::string result;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i > 0) result += "\n";
        std::string lineText = lines[i].getPlainText();
        
        // Replace placeholders
        for (const auto& [key, value] : values) {
            size_t pos = 0;
            while ((pos = lineText.find(key, pos)) != std::string::npos) {
                lineText.replace(pos, key.length(), value);
                pos += value.length();
            }
        }
        result += lineText;
    }
    return result;
}

// ============================================================================
// TextFile implementation
// ============================================================================

const TextEntry* TextFile::getEntry(const std::string& name) const {
    auto it = entryIndex_.find(name);
    if (it != entryIndex_.end()) {
        return &entries_[it->second];
    }
    return nullptr;
}

TextEntry* TextFile::getEntry(const std::string& name) {
    auto it = entryIndex_.find(name);
    if (it != entryIndex_.end()) {
        return &entries_[it->second];
    }
    return nullptr;
}

std::vector<std::string> TextFile::getEntryNames() const {
    std::vector<std::string> names;
    names.reserve(entries_.size());
    for (const auto& entry : entries_) {
        names.push_back(entry.name);
    }
    return names;
}

bool TextFile::hasEntry(const std::string& name) const {
    return entryIndex_.find(name) != entryIndex_.end();
}

void TextFile::addEntry(TextEntry entry) {
    std::string name = entry.name;
    entryIndex_[name] = entries_.size();
    entries_.push_back(std::move(entry));
}

std::vector<const TextEntry*> TextFile::getEntriesByPrefix(const std::string& prefix) const {
    std::vector<const TextEntry*> result;
    for (const auto& entry : entries_) {
        if (entry.name.compare(0, prefix.length(), prefix) == 0) {
            result.push_back(&entry);
        }
    }
    return result;
}

// ============================================================================
// TextParser implementation
// ============================================================================

std::string TextParser::trim(const std::string& str) {
    size_t start = str.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = str.find_last_not_of(" \t\r\n");
    return str.substr(start, end - start + 1);
}

bool TextParser::startsWith(const std::string& str, const std::string& prefix) {
    return str.compare(0, prefix.length(), prefix) == 0;
}

TextFile TextParser::parse(const std::string& content) const {
    TextFile file;
    ParseState state;
    
    std::istringstream stream(content);
    std::string line;
    
    while (std::getline(stream, line)) {
        // Remove carriage return if present (Windows line endings)
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        parseLine(line, state, file);
        if (state.terminated) {
            break;
        }
    }
    
    return file;
}

TextFile TextParser::parseFile(const std::string& path) const {
    std::ifstream file(path);
    if (!file.is_open()) {
        return TextFile();
    }
    
    std::stringstream buffer;
    buffer << file.rdbuf();
    return parse(buffer.str());
}

void TextParser::parseLine(const std::string& line, ParseState& state, TextFile& file) const {
    std::string trimmedLine = trim(line);
    
    // Empty line
    if (trimmedLine.empty()) {
        state.inEmphasis = false;
        if (state.currentEntry && !state.inOptions) {
            // If we already have content lines, mark that we saw an empty line
            // This signals that subsequent lines should be treated as options
            if (!state.currentEntry->lines.empty()) {
                state.sawEmptyLine = true;
            }
        }
        return;
    }
    
    // Comment line (starts with ;)
    if (trimmedLine[0] == ';') {
        return;
    }
    
    // Label comment (starts with @;)
    if (startsWith(trimmedLine, "@;")) {
        state.currentLabel = trim(trimmedLine.substr(2));
        return;
    }
    
    // Commented out entry (starts with @@)
    if (startsWith(trimmedLine, "@@")) {
        // Skip commented entries
        return;
    }
    
    // Entry or directive (starts with @)
    if (trimmedLine[0] == '@') {
        std::string directive = trimmedLine.substr(1);

        if (directive == "END") {
            state.currentEntry = nullptr;
            state.inOptions = false;
            state.sawEmptyLine = false;
            state.inEmphasis = false;
            state.terminated = true;
            return;
        }
        
        // Check if it's a directive (lowercase or has =)
        bool isDirective = false;
        if (directive.find('=') != std::string::npos) {
            isDirective = true;
        } else {
            // Check if first char is lowercase (directive) or uppercase (entry name)
            if (!directive.empty() && std::islower(directive[0])) {
                isDirective = true;
            }
        }
        
        if (isDirective) {
            parseDirective(directive, state);
        } else {
            // New entry
            TextEntry entry;
            entry.name = directive;
            entry.label = state.currentLabel;
            state.currentLabel.clear();
            
            file.addEntry(std::move(entry));
            state.currentEntry = file.getEntry(directive);
            state.inOptions = false;
            state.sawEmptyLine = false;
            state.inEmphasis = false;
        }
        return;
    }
    
    // Regular content line
    if (state.currentEntry) {
        const bool looksLikeImplicitIndentedOption =
            !state.inOptions &&
            !state.sawEmptyLine &&
            !state.currentEntry->lines.empty() &&
            !line.empty() &&
            (line[0] == ' ' || line[0] == '\t') &&
            (state.currentEntry->lines.size() == 1 || !state.currentEntry->options.empty());

        if (state.inOptions || state.sawEmptyLine || looksLikeImplicitIndentedOption) {
            // This is an option line (either explicit @options or implicit after empty line)
            TextOption option;
            option.rawText = trimmedLine;

            const size_t firstContent = line.find_first_not_of(" \t");
            if (firstContent != std::string::npos) {
                option.indentLevel = static_cast<int>(firstContent / 2);
            }

            option.text = parseFormattedLine(line);
            state.currentEntry->options.push_back(std::move(option));
        } else if (isTableRow(trimmedLine)) {
            // Table data
            state.currentEntry->isTable = true;
            auto row = parseTableRow(trimmedLine);
            state.currentEntry->tableRows.push_back(row);
        } else {
            // Regular formatted text
            state.currentEntry->lines.push_back(parseFormattedLine(line, state.inEmphasis));
        }
    }
}

void TextParser::parseDirective(const std::string& directive, ParseState& state) const {
    if (!state.currentEntry) return;
    
    // Parse directive with optional value
    size_t eqPos = directive.find('=');
    std::string name, value;
    
    if (eqPos != std::string::npos) {
        name = trim(directive.substr(0, eqPos));
        value = trim(directive.substr(eqPos + 1));
    } else {
        name = trim(directive);
    }
    
    // Handle known directives
    if (name == "width") {
        state.currentEntry->ui.width = std::stoi(value);
    } else if (name == "x") {
        state.currentEntry->ui.x = std::stoi(value);
    } else if (name == "y") {
        state.currentEntry->ui.y = std::stoi(value);
    } else if (name == "default") {
        // Can be a number or text
        try {
            state.currentEntry->ui.defaultOption = std::stoi(value);
        } catch (...) {
            state.currentEntry->ui.defaultText = value;
        }
    } else if (name == "smallfont") {
        state.currentEntry->ui.smallFont = true;
    } else if (name == "checkbox") {
        state.currentEntry->ui.checkbox = true;
    } else if (name == "options") {
        state.currentEntry->ui.hasOptions = true;
        state.inOptions = true;
    }
}

FormattedText TextParser::parseFormattedLine(const std::string& line) {
    bool inEmphasis = false;
    return parseFormattedLine(line, inEmphasis);
}

FormattedText TextParser::parseFormattedLine(const std::string& line, bool& inEmphasis) {
    FormattedText result;
    std::string content = line;
    
    // Check for leading formatting characters
    size_t contentStart = 0;
    while (contentStart < content.length()) {
        if (content[contentStart] == '^') {
            if (result.centered) {
                result.newParagraph = true;
            }
            result.centered = true;
            contentStart++;
        } else if (content[contentStart] == ' ' || content[contentStart] == '\t') {
            contentStart++;
        } else {
            break;
        }
    }
    
    // Check for underscore line (spacing)
    std::string trimmed = trim(content);
    if (trimmed == "_") {
        result.underscore = true;
        inEmphasis = false;
        return result;
    }
    
    content = content.substr(contentStart);
    if (content.empty()) {
        inEmphasis = false;
        return result;
    }
    
    // Parse text spans, preserving inline hotkey markers for render-time handling.
    std::string currentText;

    auto flushCurrentText = [&]() {
        if (currentText.empty()) {
            return;
        }

        TextSpan span;
        span.text = currentText;
        span.emphasized = inEmphasis;
        result.spans.push_back(span);
        currentText.clear();
    };
    
    for (size_t i = 0; i < content.length(); ++i) {
        char c = content[i];
        
        if (c == '{') {
            flushCurrentText();
            inEmphasis = true;
        } else if (c == '}') {
            flushCurrentText();
            inEmphasis = false;
        } else {
            currentText += c;
        }
    }
    
    flushCurrentText();
    
    return result;
}

std::vector<Placeholder> TextParser::parsePlaceholders(const std::string& text) {
    std::vector<Placeholder> result;
    
    // Pattern for placeholders: %TYPE[INDEX][ suffix]
    std::regex placeholderRegex(R"(%([A-Za-z]+)(\d*)(\s+\w+)?)");
    
    auto begin = std::sregex_iterator(text.begin(), text.end(), placeholderRegex);
    auto end = std::sregex_iterator();
    
    for (auto it = begin; it != end; ++it) {
        Placeholder ph;
        std::string type = (*it)[1].str();
        std::string index = (*it)[2].str();
        std::string suffix = (*it)[3].str();
        
        if (type == "STRING") {
            ph.type = PlaceholderType::String;
        } else if (type == "NUMBER") {
            ph.type = PlaceholderType::Number;
        } else if (type == "HEX") {
            ph.type = PlaceholderType::Hex;
        } else if (type == "COUNTRY") {
            ph.type = PlaceholderType::Country;
        } else if (type == "YEAR") {
            ph.type = PlaceholderType::Year;
        } else if (type == "Fs") {
            ph.type = PlaceholderType::Fs;
        } else {
            continue;
        }
        
        if (!index.empty()) {
            try {
                ph.index = std::stoi(index);
            } catch (...) {
                ph.index = 0;
            }
        }
        
        ph.suffix = trim(suffix);
        result.push_back(ph);
    }
    
    return result;
}

std::vector<std::string> TextParser::parseTableRow(const std::string& line) {
    std::vector<std::string> result;
    std::string current;
    
    for (char c : line) {
        if (c == ',') {
            result.push_back(trim(current));
            current.clear();
        } else {
            current += c;
        }
    }
    
    // Don't forget the last value
    if (!current.empty()) {
        result.push_back(trim(current));
    }
    
    return result;
}

bool TextParser::isTableRow(const std::string& line) {
    // A table row has commas and typically starts with a name followed by numbers
    if (line.find(',') == std::string::npos) {
        return false;
    }
    
    // Check if it has at least one number after a comma
    auto parts = parseTableRow(line);
    if (parts.size() < 2) {
        return false;
    }
    
    // Check if any part after the first is a number or starts with a sign
    for (size_t i = 1; i < parts.size(); ++i) {
        const std::string& part = parts[i];
        if (part.empty()) continue;
        
        // Check if it's a number (possibly with sign)
        size_t start = 0;
        if (part[0] == '-' || part[0] == '+') start = 1;
        if (start < part.length() && std::isdigit(static_cast<unsigned char>(part[start]))) {
            return true;
        }
    }
    
    // Also consider string-only tables (like NATIONALITY)
    // If line has comma but no numbers, it might still be table data
    // We'll be conservative and only treat obvious numeric tables as tables
    return false;
}

// ============================================================================
// TextUtils implementation
// ============================================================================

namespace TextUtils {

std::string formatText(
    const std::string& text,
    const std::unordered_map<int, std::string>& stringValues,
    const std::unordered_map<int, int>& numberValues,
    const std::string& country,
    int year
) {
    std::string result = text;
    
    // Replace %STRING placeholders
    for (const auto& [index, value] : stringValues) {
        std::string placeholder = "%STRING" + std::to_string(index);
        size_t pos = 0;
        while ((pos = result.find(placeholder, pos)) != std::string::npos) {
            result.replace(pos, placeholder.length(), value);
            pos += value.length();
        }
    }
    
    // Replace %NUMBER placeholders
    for (const auto& [index, value] : numberValues) {
        std::string placeholder = "%NUMBER" + std::to_string(index);
        size_t pos = 0;
        while ((pos = result.find(placeholder, pos)) != std::string::npos) {
            std::string valueStr = std::to_string(value);
            result.replace(pos, placeholder.length(), valueStr);
            pos += valueStr.length();
        }
    }
    
    // Replace %COUNTRY
    if (!country.empty()) {
        size_t pos = 0;
        while ((pos = result.find("%COUNTRY", pos)) != std::string::npos) {
            result.replace(pos, 8, country);
            pos += country.length();
        }
    }
    
    // Replace %YEAR
    if (year > 0) {
        std::string yearStr = std::to_string(year);
        size_t pos = 0;
        while ((pos = result.find("%YEAR", pos)) != std::string::npos) {
            result.replace(pos, 5, yearStr);
            pos += yearStr.length();
        }
    }
    
    return result;
}

std::string stripFormatting(const std::string& text) {
    std::string result;
    
    for (size_t i = 0; i < text.length(); ++i) {
        char c = text[i];
        
        if (c == '{' || c == '}') {
            // Skip emphasis markers
            continue;
        } else if (c == '^') {
            // Skip centering markers
            continue;
        } else if (c == '~' && i + 1 < text.length()) {
            // Include the character after ~ but not the ~
            result += text[i + 1];
            i++;
        } else {
            result += c;
        }
    }
    
    return result;
}

char extractHotkey(const std::string& text) {
    if (text.size() < 2) {
        return '\0';
    }
    for (size_t i = 0; i + 1 < text.length(); ++i) {
        if (text[i] == '~') {
            return text[i + 1];
        }
    }
    return '\0';
}

} // namespace TextUtils

} // namespace Colonize
