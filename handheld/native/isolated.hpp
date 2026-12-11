#pragma once
#include <filesystem>
#include <stdexcept>

inline std::filesystem::path newVerificationDirectory(const std::filesystem::path& path) {
    namespace fs = std::filesystem;
    if (path.empty() || !path.has_filename()) throw std::runtime_error("Missing verification directory");
    const auto absolute = fs::absolute(path);
    fs::path current;
    for (const auto& part : absolute.parent_path()) {
        current /= part;
        if (part == ".." || fs::is_symlink(current) || !fs::is_directory(current))
            throw std::runtime_error("Use an existing, non-symlink parent without traversal");
    }
    if (!fs::create_directory(absolute)) throw std::runtime_error("Verification requires a NEW directory");
    fs::permissions(absolute, fs::perms::owner_all);
    return absolute;
}
