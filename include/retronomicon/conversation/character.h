#pragma once

#include <string>
#include <unordered_map>

namespace retronomicon::conversation {

/// Part of an image that shows one expression, in pixels from the top left.
struct Portrait {
    std::string image;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

class Character {
public:
    std::string id;
    std::string displayName;
    std::unordered_map<std::string, Portrait> portraits; ///< Keyed by expression.

    /**
     * Find the portrait for an expression. An empty expression means "default". A missing
     * one also uses "default" and prints a diagnostic.
     *
     * Returns nullptr if there is no default either. The character owns the result.
     */
    const Portrait* findPortrait(const std::string& expression) const;
};

/// Characters keyed by ID, which is what a node's `speaker` refers to.
using CharacterMap = std::unordered_map<std::string, Character>;

} // namespace retronomicon::conversation
