#include "colonize/TextParser.h"
#include <sstream>
#include <fstream>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <regex>
#include <type_traits>

namespace Colonize {

namespace {

std::string toLowerAscii(std::string_view input) {
    std::string out(input);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

std::string toUpperAscii(std::string_view input) {
    std::string out(input);
    for (char& ch : out) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return out;
}

bool isDigitsOnly(std::string_view s) {
    if (s.empty()) {
        return false;
    }
    for (char ch : s) {
        if (!std::isdigit(static_cast<unsigned char>(ch))) {
            return false;
        }
    }
    return true;
}

std::optional<bool> parseBoolValue(std::string_view raw) {
    const std::string lower = toLowerAscii(TextParser::trim(std::string(raw)));
    if (lower.empty() || lower == "true" || lower == "1" || lower == "yes") {
        return true;
    }
    if (lower == "false" || lower == "0" || lower == "no") {
        return false;
    }
    return std::nullopt;
}

std::string normalizeMatchText(std::string_view raw) {
    std::string stripped;
    stripped.reserve(raw.size());
    for (char ch : raw) {
        if (ch == '~' || ch == '#' || ch == '{' || ch == '}') {
            continue;
        }
        stripped.push_back(ch);
    }

    std::string collapsed;
    collapsed.reserve(stripped.size());
    bool prevSpace = true;
    for (char ch : stripped) {
        if (std::isspace(static_cast<unsigned char>(ch))) {
            if (!prevSpace) {
                collapsed.push_back(' ');
                prevSpace = true;
            }
        } else {
            collapsed.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
            prevSpace = false;
        }
    }
    if (!collapsed.empty() && collapsed.back() == ' ') {
        collapsed.pop_back();
    }
    return collapsed;
}

std::optional<OptionControlType> parseOptionControlType(std::string_view raw) {
    const std::string lower = toLowerAscii(TextParser::trim(std::string(raw)));
    if (lower == "dropdown" || lower == "select" || lower == "choice") {
        return OptionControlType::Dropdown;
    }
    if (lower == "checkbox" || lower == "check" || lower == "toggle") {
        return OptionControlType::Checkbox;
    }
    if (lower == "input" || lower == "text") {
        return OptionControlType::Input;
    }
    if (lower == "dir" || lower == "directory") {
        return OptionControlType::DirectoryInput;
    }
    if (lower == "file") {
        return OptionControlType::FileInput;
    }
    if (lower == "default" || lower == "button" || lower == "normal") {
        return OptionControlType::Default;
    }
    return std::nullopt;
}

std::vector<std::string> parsePipeChoices(std::string_view raw) {
    std::vector<std::string> choices;
    size_t start = 0;
    while (start <= raw.size()) {
        const size_t sep = raw.find('|', start);
        const std::string_view part = (sep == std::string_view::npos)
            ? raw.substr(start)
            : raw.substr(start, sep - start);
        std::string trimmed = TextParser::trim(std::string(part));
        if (!trimmed.empty()) {
            choices.push_back(std::move(trimmed));
        }
        if (sep == std::string_view::npos) {
            break;
        }
        start = sep + 1;
    }
    return choices;
}

void extractInlineOptionMetadata(std::string& line,
                                 std::string& id,
                                 std::string& action,
                                 std::string& dialog,
                                 std::optional<OptionControlType>& controlType,
                                 std::vector<std::string>& choices) {
    size_t trimmedEnd = line.size();
    while (trimmedEnd > 0 &&
           (line[trimmedEnd - 1] == ' ' || line[trimmedEnd - 1] == '\t' ||
            line[trimmedEnd - 1] == '\r')) {
        --trimmedEnd;
    }
    if (trimmedEnd == 0) {
        return;
    }

    struct TagMatch {
        size_t tagStart = 0;
        size_t valStart = 0;
        std::string key;
    };
    std::vector<TagMatch> matches;

    auto isKnownKey = [](std::string_view k) {
        return k == "id" || k == "action" || k == "dialog" ||
               k == "type" || k == "choices";
    };

    for (size_t i = 1; i + 2 < trimmedEnd; ++i) {
        if ((line[i - 1] != ' ' && line[i - 1] != '\t') || line[i] != '@') {
            continue;
        }
        size_t eq = i + 1;
        while (eq < trimmedEnd && line[eq] != '=' &&
               line[eq] != ' ' && line[eq] != '\t') {
            ++eq;
        }
        if (eq >= trimmedEnd || line[eq] != '=' || eq <= i + 1) {
            continue;
        }
        const std::string key = toLowerAscii(std::string_view(line.data() + i + 1, eq - (i + 1)));
        if (isKnownKey(key)) {
            matches.push_back(TagMatch{i, eq + 1, key});
        }
    }

    if (matches.empty()) {
        return;
    }

    auto parseSingleTokenValue = [](std::string_view raw) -> std::optional<std::string> {
        const std::string trimmed = TextParser::trim(std::string(raw));
        if (trimmed.empty() || trimmed.find_first_of(" \t\r\n") != std::string::npos) {
            return std::nullopt;
        }
        return trimmed;
    };

    // Only strip a trailing contiguous run of valid metadata tags
    size_t validStartIdx = matches.size();
    for (size_t k = matches.size(); k > 0; --k) {
        const size_t idx = k - 1;
        const size_t valEnd = (idx + 1 < matches.size()) ? matches[idx + 1].tagStart : trimmedEnd;
        const std::string_view rawVal(line.data() + matches[idx].valStart,
                                      valEnd - matches[idx].valStart);
        bool ok = false;
        if (matches[idx].key == "id" || matches[idx].key == "action" || matches[idx].key == "dialog") {
            ok = parseSingleTokenValue(rawVal).has_value();
        } else if (matches[idx].key == "type") {
            if (auto tok = parseSingleTokenValue(rawVal)) {
                ok = parseOptionControlType(*tok).has_value();
            }
        } else if (matches[idx].key == "choices") {
            ok = !parsePipeChoices(TextParser::trim(std::string(rawVal))).empty();
        }
        if (!ok) {
            break;
        }
        validStartIdx = idx;
    }

    if (validStartIdx >= matches.size()) {
        return;
    }

    // Apply left-to-right so rightmost duplicate wins consistently
    for (size_t idx = validStartIdx; idx < matches.size(); ++idx) {
        const size_t valEnd = (idx + 1 < matches.size()) ? matches[idx + 1].tagStart : trimmedEnd;
        const std::string rawVal = TextParser::trim(
            std::string(line.data() + matches[idx].valStart, valEnd - matches[idx].valStart));
        const std::string& key = matches[idx].key;
        if (key == "id") {
            id = rawVal;
        } else if (key == "action") {
            action = rawVal;
        } else if (key == "dialog") {
            dialog = rawVal;
        } else if (key == "type") {
            controlType = parseOptionControlType(rawVal);
        } else if (key == "choices") {
            choices = parsePipeChoices(rawVal);
        }
    }

    size_t eraseStart = matches[validStartIdx].tagStart;
    while (eraseStart > 0 && (line[eraseStart - 1] == ' ' || line[eraseStart - 1] == '\t')) {
        --eraseStart;
    }
    line.erase(eraseStart);
}

std::optional<size_t> findOptionTarget(const std::vector<TextOption>& options,
                                       const std::string& target) {
    for (size_t i = 0; i < options.size(); ++i) {
        if (!options[i].id.empty() && options[i].id == target) {
            return i;
        }
    }
    if (isDigitsOnly(target)) {
        try {
            const size_t idx = std::stoul(target);
            if (idx < options.size()) {
                return idx;
            }
        } catch (...) {
        }
    }
    const std::string normTarget = normalizeMatchText(target);
    if (normTarget.empty()) {
        return std::nullopt;
    }
    for (size_t i = 0; i < options.size(); ++i) {
        if (normalizeMatchText(options[i].getPlainText()) == normTarget) {
            return i;
        }
    }
    return std::nullopt;
}

std::optional<size_t> findLineTarget(const std::vector<FormattedText>& lines,
                                     const std::string& target) {
    if (isDigitsOnly(target)) {
        try {
            const size_t idx = std::stoul(target);
            if (idx < lines.size()) {
                return idx;
            }
        } catch (...) {
        }
    }
    const std::string normTarget = normalizeMatchText(target);
    if (normTarget.empty()) {
        return std::nullopt;
    }
    for (size_t i = 0; i < lines.size(); ++i) {
        if (normalizeMatchText(lines[i].getPlainText()) == normTarget) {
            return i;
        }
    }
    return std::nullopt;
}

std::optional<size_t> findTableRowTarget(const std::vector<std::vector<std::string>>& rows,
                                         const std::string& target) {
    if (isDigitsOnly(target)) {
        try {
            const size_t idx = std::stoul(target);
            if (idx < rows.size()) {
                return idx;
            }
        } catch (...) {
        }
    }
    const std::string normTarget = normalizeMatchText(target);
    if (normTarget.empty()) {
        return std::nullopt;
    }
    for (size_t i = 0; i < rows.size(); ++i) {
        if (!rows[i].empty() && normalizeMatchText(rows[i][0]) == normTarget) {
            return i;
        }
    }
    return std::nullopt;
}

struct CursorState {
    int lastGroupId = -1;
    size_t nextInsertIndex = 0;
};

template <typename Vec, typename Finder>
void applyPatchToVector(Vec& vec,
                        const EntryPatchOp& op,
                        typename Vec::value_type value,
                        CursorState& cursor,
                        Finder&& finder,
                        bool preserveBaseOrdinal = false) {
    auto resolveInsertPos = [&]() -> size_t {
        if (op.op == PatchOperation::Append) {
            return vec.size();
        }
        if (cursor.lastGroupId == op.groupId && op.groupId > 0) {
            return std::min(cursor.nextInsertIndex, vec.size());
        }

        size_t pos = vec.size();
        if (op.op == PatchOperation::InsertAt) {
            if (isDigitsOnly(op.target)) {
                try {
                    pos = std::min(static_cast<size_t>(std::stoul(op.target)), vec.size());
                } catch (...) {
                    pos = vec.size();
                }
            }
        } else if (op.op == PatchOperation::InsertBefore) {
            if (auto found = finder(vec, op.target)) {
                pos = *found;
            }
        } else if (op.op == PatchOperation::InsertAfter) {
            if (auto found = finder(vec, op.target)) {
                pos = *found + 1;
            }
        }
        return std::min(pos, vec.size());
    };

    if (op.op == PatchOperation::Replace) {
        if (auto found = finder(vec, op.target)) {
            if constexpr (std::is_same_v<typename Vec::value_type, TextOption>) {
                if (preserveBaseOrdinal && !value.baseOrdinal.has_value()) {
                    value.baseOrdinal = vec[*found].baseOrdinal;
                }
            }
            vec[*found] = std::move(value);
        }
        cursor.lastGroupId = -1;
        return;
    }

    const size_t pos = resolveInsertPos();
    vec.insert(vec.begin() + static_cast<std::ptrdiff_t>(pos), std::move(value));
    if (op.op == PatchOperation::Append) {
        cursor.lastGroupId = -1;
    } else {
        cursor.lastGroupId = op.groupId;
        cursor.nextInsertIndex = pos + 1;
    }
}

} // namespace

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
    auto it = entryIndex_.find(name);
    if (it != entryIndex_.end()) {
        entries_[it->second] = std::move(entry);
        return;
    }
    entryIndex_[name] = entries_.size();
    entries_.push_back(std::move(entry));
}

void TextFile::mergeEntry(TextEntry overlayEntry) {
    if (overlayEntry.mergeMode == EntryMergeMode::Inherit) {
        TextEntry* base = getEntry(overlayEntry.name);
        if (!base) {
            // Standalone @INHERIT with no base match: register cleanly.
            // Promote checkbox shorthand lines if needed.
            if (overlayEntry.ui.checkbox && overlayEntry.options.empty() &&
                !overlayEntry.ui.hasOptions && !overlayEntry.hasExplicitLines &&
                !overlayEntry.patchOps.empty()) {
                overlayEntry.lines.clear();
                for (const auto& op : overlayEntry.patchOps) {
                    if (op.kind != EntryPatchOp::TargetKind::Line ||
                        op.op == PatchOperation::Remove) {
                        continue;
                    }
                    std::string lineCopy = op.rawLine;
                    std::string id;
                    std::string action;
                    std::string dialog;
                    std::optional<OptionControlType> controlType;
                    std::vector<std::string> choices;
                    extractInlineOptionMetadata(lineCopy, id, action, dialog, controlType, choices);
                    if (id.empty()) id = op.pendingId;
                    if (action.empty()) action = op.pendingAction;
                    if (dialog.empty()) dialog = op.pendingDialog;
                    if (!controlType.has_value()) controlType = op.pendingControlType;
                    if (choices.empty()) choices = op.pendingChoices;
                    TextOption opt;
                    opt.rawText = TextParser::trim(lineCopy);
                    const size_t firstContent = lineCopy.find_first_not_of(" \t");
                    if (firstContent != std::string::npos) {
                        opt.indentLevel = static_cast<int>(firstContent / 2);
                    }
                    opt.text = TextParser::parseFormattedLine(lineCopy);
                    opt.id = std::move(id);
                    opt.action = std::move(action);
                    opt.dialog = std::move(dialog);
                    opt.controlType = controlType.value_or(OptionControlType::Default);
                    opt.choices = std::move(choices);
                    overlayEntry.options.push_back(std::move(opt));
                }
            }
            overlayEntry.mergeMode = EntryMergeMode::Default;
            overlayEntry.patchOps.clear();
            addEntry(std::move(overlayEntry));
            return;
        }

        if (!overlayEntry.label.empty()) {
            base->label = overlayEntry.label;
        }
        if (overlayEntry.ui.width.has_value()) {
            base->ui.width = overlayEntry.ui.width;
        }
        if (overlayEntry.ui.x.has_value()) {
            base->ui.x = overlayEntry.ui.x;
        }
        if (overlayEntry.ui.y.has_value()) {
            base->ui.y = overlayEntry.ui.y;
        }
        if (overlayEntry.ui.defaultOption.has_value()) {
            base->ui.defaultOption = overlayEntry.ui.defaultOption;
            base->ui.defaultText.reset();
        } else if (overlayEntry.ui.defaultText.has_value()) {
            base->ui.defaultText = overlayEntry.ui.defaultText;
            base->ui.defaultOption.reset();
        }
        if (overlayEntry.ui.advisor.has_value()) {
            base->ui.advisor = overlayEntry.ui.advisor;
        }
        if (overlayEntry.ui.portrait.has_value()) {
            base->ui.portrait = overlayEntry.ui.portrait;
        }
        if (overlayEntry.ui.smallFontOverride.has_value()) {
            base->ui.smallFont = *overlayEntry.ui.smallFontOverride;
            base->ui.smallFontOverride = overlayEntry.ui.smallFontOverride;
        }
        if (overlayEntry.ui.checkboxOverride.has_value()) {
            base->ui.checkbox = *overlayEntry.ui.checkboxOverride;
            base->ui.checkboxOverride = overlayEntry.ui.checkboxOverride;
        }
        if (overlayEntry.ui.hasOptions) {
            base->ui.hasOptions = true;
        }

        const bool promoteCheckboxLines =
            base->ui.checkbox &&
            !overlayEntry.ui.hasOptions && !overlayEntry.hasExplicitLines;

        CursorState lineCursor;
        CursorState optionCursor;
        CursorState tableCursor;

        for (const auto& op : overlayEntry.patchOps) {
            if (op.op == PatchOperation::Remove) {
                auto kind = op.kind;
                if (kind == EntryPatchOp::TargetKind::Auto) {
                    if (promoteCheckboxLines && findOptionTarget(base->options, op.target).has_value()) {
                        kind = EntryPatchOp::TargetKind::Option;
                    } else if (!base->options.empty() && findOptionTarget(base->options, op.target).has_value()) {
                        kind = EntryPatchOp::TargetKind::Option;
                    } else if (!base->tableRows.empty() && findTableRowTarget(base->tableRows, op.target).has_value()) {
                        kind = EntryPatchOp::TargetKind::TableRow;
                    } else {
                        kind = EntryPatchOp::TargetKind::Line;
                    }
                }
                if (kind == EntryPatchOp::TargetKind::Option) {
                    if (auto idx = findOptionTarget(base->options, op.target)) {
                        base->options.erase(base->options.begin() + static_cast<std::ptrdiff_t>(*idx));
                    }
                } else if (kind == EntryPatchOp::TargetKind::TableRow) {
                    if (auto idx = findTableRowTarget(base->tableRows, op.target)) {
                        base->tableRows.erase(base->tableRows.begin() + static_cast<std::ptrdiff_t>(*idx));
                    }
                } else if (kind == EntryPatchOp::TargetKind::Line) {
                    if (auto idx = findLineTarget(base->lines, op.target)) {
                        base->lines.erase(base->lines.begin() + static_cast<std::ptrdiff_t>(*idx));
                    }
                }
                continue;
            }

            const bool promoteTargetMatchedOption =
                !overlayEntry.hasExplicitLines &&
                (op.op == PatchOperation::Replace ||
                 op.op == PatchOperation::InsertBefore ||
                 op.op == PatchOperation::InsertAfter) &&
                !base->options.empty() &&
                !findLineTarget(base->lines, op.target).has_value() &&
                findOptionTarget(base->options, op.target).has_value();

            if (op.kind == EntryPatchOp::TargetKind::Line &&
                (promoteCheckboxLines || promoteTargetMatchedOption)) {
                std::string lineCopy = op.rawLine;
                std::string id;
                std::string action;
                std::string dialog;
                std::optional<OptionControlType> controlType;
                std::vector<std::string> choices;
                extractInlineOptionMetadata(lineCopy, id, action, dialog, controlType, choices);
                if (id.empty()) id = op.pendingId;
                if (action.empty()) action = op.pendingAction;
                if (dialog.empty()) dialog = op.pendingDialog;
                if (!controlType.has_value()) controlType = op.pendingControlType;
                if (choices.empty()) choices = op.pendingChoices;

                TextOption opt;
                opt.rawText = TextParser::trim(lineCopy);
                const size_t firstContent = lineCopy.find_first_not_of(" \t");
                if (firstContent != std::string::npos) {
                    opt.indentLevel = static_cast<int>(firstContent / 2);
                }
                opt.text = TextParser::parseFormattedLine(lineCopy);
                opt.id = std::move(id);
                opt.action = std::move(action);
                opt.dialog = std::move(dialog);
                opt.controlType = controlType.value_or(OptionControlType::Default);
                opt.choices = std::move(choices);
                applyPatchToVector(base->options, op, std::move(opt), optionCursor, findOptionTarget, true);
                continue;
            }

            if (op.kind == EntryPatchOp::TargetKind::Option && op.option.has_value()) {
                applyPatchToVector(base->options, op, *op.option, optionCursor, findOptionTarget, true);
            } else if (op.kind == EntryPatchOp::TargetKind::TableRow && op.tableRow.has_value()) {
                base->isTable = true;
                applyPatchToVector(base->tableRows, op, *op.tableRow, tableCursor, findTableRowTarget);
            } else if (op.kind == EntryPatchOp::TargetKind::Line && op.line.has_value()) {
                applyPatchToVector(base->lines, op, *op.line, lineCursor, findLineTarget);
            }
        }
        return;
    }

    // Default or Override: replace in place if present, or append if new
    overlayEntry.mergeMode = EntryMergeMode::Default;
    overlayEntry.patchOps.clear();
    addEntry(std::move(overlayEntry));
}

void TextFile::mergeFrom(const TextFile& overlay) {
    for (const auto& entry : overlay.entries_) {
        mergeEntry(entry);
    }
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
    flushActiveEntry(state, file);

    return file;
}

void TextParser::flushActiveEntry(ParseState& state, TextFile& file) const {
    if (!state.activeEntry.has_value()) {
        return;
    }
    TextEntry finished = std::move(*state.activeEntry);
    state.activeEntry.reset();
    state.currentEntry = nullptr;

    if (finished.mergeMode == EntryMergeMode::Inherit && file.hasEntry(finished.name)) {
        TextEntry* existing = file.getEntry(finished.name);
        if (existing && existing->mergeMode == EntryMergeMode::Inherit) {
            if (!finished.label.empty()) existing->label = finished.label;
            if (finished.ui.width.has_value()) existing->ui.width = finished.ui.width;
            if (finished.ui.x.has_value()) existing->ui.x = finished.ui.x;
            if (finished.ui.y.has_value()) existing->ui.y = finished.ui.y;
            if (finished.ui.defaultOption.has_value()) {
                existing->ui.defaultOption = finished.ui.defaultOption;
                existing->ui.defaultText.reset();
            } else if (finished.ui.defaultText.has_value()) {
                existing->ui.defaultText = finished.ui.defaultText;
                existing->ui.defaultOption.reset();
            }
            if (finished.ui.advisor.has_value()) existing->ui.advisor = finished.ui.advisor;
            if (finished.ui.portrait.has_value()) existing->ui.portrait = finished.ui.portrait;
            if (finished.ui.smallFontOverride.has_value()) {
                existing->ui.smallFont = *finished.ui.smallFontOverride;
                existing->ui.smallFontOverride = finished.ui.smallFontOverride;
            }
            if (finished.ui.checkboxOverride.has_value()) {
                existing->ui.checkbox = *finished.ui.checkboxOverride;
                existing->ui.checkboxOverride = finished.ui.checkboxOverride;
            }
            if (finished.ui.hasOptions) existing->ui.hasOptions = true;
            if (finished.hasExplicitLines) existing->hasExplicitLines = true;

            int maxGroup = 0;
            for (const auto& op : existing->patchOps) {
                maxGroup = std::max(maxGroup, op.groupId);
            }
            for (auto op : finished.patchOps) {
                if (op.groupId > 0) {
                    op.groupId += maxGroup + 1;
                }
                existing->patchOps.push_back(std::move(op));
            }
            return;
        }
        file.mergeEntry(std::move(finished));
        return;
    }

    file.addEntry(std::move(finished));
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

std::string TextParser::companionExtPath(const std::string& basePath) {
    return basePath + ".EXT";
}

TextFile TextParser::parseFileWithOverlays(const std::string& basePath,
                                           const std::vector<std::string>& overlayPaths) const {
    TextFile base = parseFile(basePath);
    if (base.getEntries().empty()) {
        return base;
    }

    for (const auto& overlayPath : overlayPaths) {
        std::error_code ec;
        if (overlayPath.empty() || !std::filesystem::exists(overlayPath, ec)) {
            continue;
        }
        TextFile overlay = parseFile(overlayPath);
        base.mergeFrom(overlay);
    }

    return base;
}

TextFile TextParser::parseFileWithCompanionExt(const std::string& basePath) const {
    return parseFileWithOverlays(basePath, {companionExtPath(basePath)});
}

void TextParser::parseLine(const std::string& line, ParseState& state, TextFile& file) const {
    std::string trimmedLine = trim(line);
    
    // Empty line
    if (trimmedLine.empty()) {
        state.inEmphasis = false;
        if (state.currentEntry && !state.inOptions &&
            !state.currentEntry->hasExplicitLines) {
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
            flushActiveEntry(state, file);
            state.resetEntryState();
            state.terminated = true;
            return;
        }

        // Recognize uppercase overlay/section directives when inside an entry
        if (state.currentEntry) {
            const std::string upperDirective = toUpperAscii(directive);
            if (upperDirective == "OVERRIDE" || upperDirective == "INHERIT" ||
                upperDirective == "APPEND" || upperDirective == "LINES") {
                parseDirective(toLowerAscii(directive), state);
                return;
            }
        }
        
        // Check if it's a directive (lowercase or has =)
        bool isDirective = false;
        if (directive.find('=') != std::string::npos) {
            isDirective = true;
        } else {
            // Check if first char is lowercase (directive) or uppercase (entry name)
            if (!directive.empty() && std::islower(static_cast<unsigned char>(directive[0]))) {
                isDirective = true;
            }
        }
        
        if (isDirective) {
            parseDirective(directive, state);
        } else {
            // New entry (flush any previous entry first)
            flushActiveEntry(state, file);
            state.activeEntry.emplace();
            state.activeEntry->name = directive;
            state.activeEntry->label = state.currentLabel;
            state.currentLabel.clear();
            state.currentEntry = &*state.activeEntry;
            state.resetEntryState();
        }
        return;
    }
    
    // Regular content line
    if (state.currentEntry) {
        const bool inheritMenuIndentedOption =
            (state.currentEntry->mergeMode == EntryMergeMode::Inherit) &&
            !state.inOptions &&
            state.currentEntry->lines.empty() &&
            !state.currentEntry->hasExplicitLines &&
            !line.empty() &&
            (line[0] == ' ' || line[0] == '\t');

        const bool looksLikeImplicitIndentedOption =
            !state.inOptions &&
            !state.sawEmptyLine &&
            !state.currentEntry->lines.empty() &&
            !line.empty() &&
            (line[0] == ' ' || line[0] == '\t') &&
            (state.currentEntry->lines.size() == 1 || !state.currentEntry->options.empty());

        if (state.inOptions || state.sawEmptyLine || looksLikeImplicitIndentedOption || inheritMenuIndentedOption) {
            // This is an option line (either explicit @options or implicit after empty line)
            std::string visibleLine = line;
            std::string optId;
            std::string optAction;
            std::string optDialog;
            std::optional<OptionControlType> optControlType;
            std::vector<std::string> optChoices;
            extractInlineOptionMetadata(visibleLine, optId, optAction, optDialog, optControlType, optChoices);
            if (optId.empty()) optId = state.pendingOptionId;
            if (optAction.empty()) optAction = state.pendingOptionAction;
            if (optDialog.empty()) optDialog = state.pendingOptionDialog;
            if (!optControlType.has_value()) optControlType = state.pendingOptionControlType;
            if (optChoices.empty()) optChoices = state.pendingOptionChoices;
            state.pendingOptionId.clear();
            state.pendingOptionAction.clear();
            state.pendingOptionDialog.clear();
            state.pendingOptionControlType.reset();
            state.pendingOptionChoices.clear();

            TextOption option;
            option.rawText = trim(visibleLine);

            const size_t firstContent = visibleLine.find_first_not_of(" \t");
            if (firstContent != std::string::npos) {
                option.indentLevel = static_cast<int>(firstContent / 2);
            }

            option.text = parseFormattedLine(visibleLine);
            option.id = std::move(optId);
            option.action = std::move(optAction);
            option.dialog = std::move(optDialog);
            option.controlType = optControlType.value_or(OptionControlType::Default);
            option.choices = std::move(optChoices);
            if (state.currentEntry->mergeMode != EntryMergeMode::Inherit) {
                option.baseOrdinal = state.currentEntry->options.size();
            }

            if (state.currentEntry->mergeMode == EntryMergeMode::Inherit) {
                EntryPatchOp op;
                op.op = state.pendingPatchOp;
                op.kind = EntryPatchOp::TargetKind::Option;
                op.target = state.pendingPatchTarget;
                op.groupId = state.patchGroupId;
                op.option = option;
                state.currentEntry->patchOps.push_back(std::move(op));
                if (state.pendingPatchOp == PatchOperation::Replace) {
                    state.pendingPatchOp = PatchOperation::Append;
                    state.pendingPatchTarget.clear();
                }
            }

            state.currentEntry->options.push_back(std::move(option));
        } else if (isTableRow(trimmedLine)) {
            // Table data
            state.currentEntry->isTable = true;
            auto row = parseTableRow(trimmedLine);
            if (state.currentEntry->mergeMode == EntryMergeMode::Inherit) {
                EntryPatchOp op;
                op.op = state.pendingPatchOp;
                op.kind = EntryPatchOp::TargetKind::TableRow;
                op.target = state.pendingPatchTarget;
                op.groupId = state.patchGroupId;
                op.tableRow = row;
                state.currentEntry->patchOps.push_back(std::move(op));
                if (state.pendingPatchOp == PatchOperation::Replace) {
                    state.pendingPatchOp = PatchOperation::Append;
                    state.pendingPatchTarget.clear();
                }
            }
            state.currentEntry->tableRows.push_back(std::move(row));
        } else {
            // Regular formatted text
            FormattedText parsedLine = parseFormattedLine(line, state.inEmphasis);
            if (state.currentEntry->mergeMode == EntryMergeMode::Inherit) {
                EntryPatchOp op;
                op.op = state.pendingPatchOp;
                op.kind = EntryPatchOp::TargetKind::Line;
                op.target = state.pendingPatchTarget;
                op.groupId = state.patchGroupId;
                op.line = parsedLine;
                op.rawLine = line;
                op.pendingId = std::move(state.pendingOptionId);
                op.pendingAction = std::move(state.pendingOptionAction);
                op.pendingDialog = std::move(state.pendingOptionDialog);
                op.pendingControlType = state.pendingOptionControlType;
                op.pendingChoices = std::move(state.pendingOptionChoices);
                state.pendingOptionId.clear();
                state.pendingOptionAction.clear();
                state.pendingOptionDialog.clear();
                state.pendingOptionControlType.reset();
                state.pendingOptionChoices.clear();
                state.currentEntry->patchOps.push_back(std::move(op));
                if (state.pendingPatchOp == PatchOperation::Replace) {
                    state.pendingPatchOp = PatchOperation::Append;
                    state.pendingPatchTarget.clear();
                }
            }
            state.currentEntry->lines.push_back(std::move(parsedLine));
        }
    }
}

void TextParser::parseDirective(const std::string& directive, ParseState& state) const {
    if (!state.currentEntry) return;
    
    // Parse directive with optional value
    size_t eqPos = directive.find('=');
    std::string name, value;
    
    if (eqPos != std::string::npos) {
        name = toLowerAscii(trim(directive.substr(0, eqPos)));
        value = trim(directive.substr(eqPos + 1));
    } else {
        name = toLowerAscii(trim(directive));
    }
    
    // Handle known directives
    if (name == "width") {
        try {
            state.currentEntry->ui.width = std::stoi(value);
        } catch (...) {
        }
    } else if (name == "x") {
        try {
            state.currentEntry->ui.x = std::stoi(value);
        } catch (...) {
        }
    } else if (name == "y") {
        try {
            state.currentEntry->ui.y = std::stoi(value);
        } catch (...) {
        }
    } else if (name == "default") {
        // Can be a number or text
        if (!value.empty()) {
            try {
                size_t pos = 0;
                int opt = std::stoi(value, &pos);
                if (pos == value.size()) {
                    state.currentEntry->ui.defaultOption = opt;
                    state.currentEntry->ui.defaultText.reset();
                } else {
                    state.currentEntry->ui.defaultText = value;
                    state.currentEntry->ui.defaultOption.reset();
                }
            } catch (...) {
                state.currentEntry->ui.defaultText = value;
                state.currentEntry->ui.defaultOption.reset();
            }
        }
    } else if (name == "smallfont") {
        if (auto parsed = parseBoolValue(value)) {
            state.currentEntry->ui.smallFont = *parsed;
            state.currentEntry->ui.smallFontOverride = *parsed;
        }
    } else if (name == "checkbox") {
        if (auto parsed = parseBoolValue(value)) {
            state.currentEntry->ui.checkbox = *parsed;
            state.currentEntry->ui.checkboxOverride = *parsed;
        }
    } else if (name == "advisor") {
        if (!value.empty()) {
            state.currentEntry->ui.advisor = value;
        }
    } else if (name == "portrait") {
        if (!value.empty()) {
            state.currentEntry->ui.portrait = value;
        }
    } else if (name == "options") {
        state.currentEntry->ui.hasOptions = true;
        state.inOptions = true;
    } else if (name == "lines") {
        state.inOptions = false;
        state.sawEmptyLine = false;
        state.currentEntry->hasExplicitLines = true;
    } else if (name == "override") {
        state.currentEntry->mergeMode = EntryMergeMode::Override;
    } else if (name == "inherit") {
        state.currentEntry->mergeMode = EntryMergeMode::Inherit;
    } else if (name == "id") {
        state.pendingOptionId = value;
    } else if (name == "action") {
        state.pendingOptionAction = value;
    } else if (name == "dialog") {
        state.pendingOptionDialog = value;
    } else if (name == "type") {
        if (auto parsed = parseOptionControlType(value)) {
            state.pendingOptionControlType = *parsed;
        }
    } else if (name == "choices") {
        state.pendingOptionChoices = parsePipeChoices(value);
    } else if (name == "append") {
        state.pendingPatchOp = PatchOperation::Append;
        state.pendingPatchTarget.clear();
        ++state.patchGroupId;
    } else if (name == "insert") {
        state.pendingPatchOp = PatchOperation::InsertAt;
        state.pendingPatchTarget = value;
        ++state.patchGroupId;
    } else if (name == "before") {
        state.pendingPatchOp = PatchOperation::InsertBefore;
        state.pendingPatchTarget = value;
        ++state.patchGroupId;
    } else if (name == "after") {
        state.pendingPatchOp = PatchOperation::InsertAfter;
        state.pendingPatchTarget = value;
        ++state.patchGroupId;
    } else if (name == "replace") {
        state.pendingPatchOp = PatchOperation::Replace;
        state.pendingPatchTarget = value;
        ++state.patchGroupId;
    } else if (name == "remove") {
        EntryPatchOp op;
        op.op = PatchOperation::Remove;
        if (state.inOptions || state.sawEmptyLine) {
            op.kind = EntryPatchOp::TargetKind::Option;
        } else if (state.currentEntry->hasExplicitLines) {
            op.kind = EntryPatchOp::TargetKind::Line;
        } else {
            op.kind = EntryPatchOp::TargetKind::Auto;
        }
        op.target = value;
        op.groupId = ++state.patchGroupId;
        state.pendingPatchOp = PatchOperation::Append;
        state.pendingPatchTarget.clear();
        state.currentEntry->patchOps.push_back(std::move(op));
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
