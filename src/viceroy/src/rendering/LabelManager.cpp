#include "LabelManager.h"
#include <iostream>

namespace Viceroy {

bool LabelManager::loadFromFile(const std::string& path) {
    Colonize::TextParser parser;
    Colonize::TextFile textFile = parser.parseFileWithCompanionExt(path);
    
    if (textFile.getEntries().empty()) {
        std::cerr << "LabelManager: Failed to load labels from " << path << std::endl;
        return false;
    }
    
    loadFromTextFile(textFile);
    return !_sections.empty();
}

void LabelManager::loadFromTextFile(const Colonize::TextFile& textFile) {
    _sections.clear();
    
    for (const auto& entry : textFile.getEntries()) {
        parseSection(entry);
    }
}

void LabelManager::parseSection(const Colonize::TextEntry& entry) {
    std::vector<std::string> labels;
    
    // Each line in the entry (except comments) becomes a label
    for (const auto& line : entry.lines) {
        // Get the plain text from the formatted line
        std::string text = line.getPlainText();
        
        // Skip lines that are just comments (start with ;)
        if (!text.empty() && text[0] == ';') {
            continue;
        }
        
        labels.push_back(text);
    }
    
    if (!labels.empty()) {
        _sections[entry.name] = std::move(labels);
    }
}

std::string LabelManager::getLabel(const std::string& section, size_t index) const {
    auto it = _sections.find(section);
    if (it == _sections.end()) {
        return "";
    }
    
    if (index >= it->second.size()) {
        return "";
    }
    
    return it->second[index];
}

std::vector<std::string> LabelManager::getSection(const std::string& section) const {
    auto it = _sections.find(section);
    if (it == _sections.end()) {
        return {};
    }
    return it->second;
}

bool LabelManager::hasSection(const std::string& section) const {
    return _sections.find(section) != _sections.end();
}

size_t LabelManager::getSectionSize(const std::string& section) const {
    auto it = _sections.find(section);
    if (it == _sections.end()) {
        return 0;
    }
    return it->second.size();
}

std::vector<std::string> LabelManager::getSectionNames() const {
    std::vector<std::string> names;
    names.reserve(_sections.size());
    for (const auto& pair : _sections) {
        names.push_back(pair.first);
    }
    return names;
}

} // namespace Viceroy
