#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace Viceroy {

struct NativeFileFilter {
    std::string label;
    std::vector<std::string> extensions; // lowercase, without leading dot (e.g. {"sf2"})
};

/**
 * Open a native OS directory picker dialog.
 * Returns the selected directory path, or std::nullopt if cancelled/unavailable.
 */
std::optional<std::string> browseForDirectory(
    const std::string& prompt = "Select Folder",
    const std::string& initialDir = "");

/**
 * Open a native OS file picker dialog.
 * Returns the selected file path, or std::nullopt if cancelled/unavailable.
 */
std::optional<std::string> browseForFile(
    const std::string& prompt = "Select File",
    const std::string& initialPath = "",
    const std::vector<NativeFileFilter>& filters = {});

using DirectoryPickerFn = std::function<std::optional<std::string>(
    const std::string& prompt, const std::string& initialDir)>;
using FilePickerFn = std::function<std::optional<std::string>(
    const std::string& prompt,
    const std::string& initialPath,
    const std::vector<NativeFileFilter>& filters)>;

/**
 * Test hooks allowing headless unit tests to intercept native file/directory pickers.
 * Pass an empty std::function to restore native platform behavior.
 */
void setDirectoryPickerOverrideForTesting(DirectoryPickerFn fn);
void setFilePickerOverrideForTesting(FilePickerFn fn);

} // namespace Viceroy
