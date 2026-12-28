#pragma once

#include "retronomicon/conversation/character.h"

#include <string>

namespace retronomicon::conversation {

/// Reads character files. Every function throws std::exception on a missing or invalid file.
class CharacterLoader {
public:
    static Character loadFromFile(const std::string& path);
    static Character loadFromString(const std::string& content);

    /**
     * Load every character listed in a catalog such as characters.json.
     *
     * @param path Catalog file.
     * @param root Folder that the catalog's file paths start from. Portrait image paths
     *             are returned as written, so join them to the same folder.
     */
    static CharacterMap loadCatalog(const std::string& path, const std::string& root = ".");
};

} // namespace retronomicon::conversation
