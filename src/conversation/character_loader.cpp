#include "retronomicon/conversation/character_loader.h"

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <utility>

namespace retronomicon::conversation {
namespace {

using json = nlohmann::json;

json readJson(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        throw std::runtime_error("failed to open character file: " + path);
    }
    try {
        return json::parse(file);
    } catch (const json::exception& error) {
        throw std::runtime_error(path + ": " + error.what());
    }
}

Character parseCharacter(const json& root) {
    Character character;
    character.id = root.at("id").get<std::string>();
    if (character.id.empty()) {
        throw std::runtime_error("character id is empty");
    }
    character.displayName = root.value("displayName", root.value("name", character.id));

    // Other modules keep their own sections in the same file.
    const auto section = root.find("retronomicon-conversation");
    if (section == root.end() || !section->contains("sprite")) {
        return character;
    }

    const auto& sprite = section->at("sprite");
    const auto image = sprite.at("filepath").get<std::string>();
    const int width = sprite.at("width").get<int>();
    const int height = sprite.at("height").get<int>();
    if (width <= 0 || height <= 0) {
        throw std::runtime_error("character '" + character.id + "' has an invalid portrait size");
    }

    for (const auto& expression : sprite.at("expression")) {
        const auto name = expression.at("name").get<std::string>();
        // The file gives the column and row of each expression in the image.
        const int column = expression.at("asset_x_pos").get<int>();
        const int row = expression.at("asset_y_pos").get<int>();
        if (column < 0 || row < 0) {
            throw std::runtime_error("character '" + character.id + "' has an invalid '" + name + "' position");
        }
        if (!character.portraits.emplace(name, Portrait{image, column * width, row * height, width, height}).second) {
            throw std::runtime_error("character '" + character.id + "' repeats '" + name + "'");
        }
    }
    return character;
}

} // namespace

Character CharacterLoader::loadFromFile(const std::string& path) {
    const auto root = readJson(path);
    try {
        return parseCharacter(root);
    } catch (const std::exception& error) {
        throw std::runtime_error(path + ": " + error.what());
    }
}

Character CharacterLoader::loadFromString(const std::string& content) {
    return parseCharacter(json::parse(content));
}

CharacterMap CharacterLoader::loadCatalog(const std::string& path, const std::string& root) {
    CharacterMap characters;
    const auto catalog = readJson(path);
    for (const auto& entry : catalog.at("characters")) {
        const auto id = entry.at("id").get<std::string>();
        const auto file = std::filesystem::path(root) / entry.at("file").get<std::string>();
        auto character = loadFromFile(file.string());
        if (character.id != id) {
            throw std::runtime_error(path + ": '" + id + "' names a file for '" + character.id + "'");
        }
        if (!characters.emplace(id, std::move(character)).second) {
            throw std::runtime_error(path + ": repeats '" + id + "'");
        }
    }
    return characters;
}

} // namespace retronomicon::conversation
