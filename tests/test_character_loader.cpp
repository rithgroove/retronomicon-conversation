#include "retronomicon/conversation/character_loader.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

using retronomicon::conversation::Character;
using retronomicon::conversation::CharacterLoader;

namespace {

const char* const jenna = R"json({
    "id": "jenna",
    "name": "Jenna Liss",
    "displayName": "Jenna",
    "retronomicon-conversation": {
        "sprite": {
            "filepath": "asset/tachi/reporter.png",
            "width": 512,
            "height": 630,
            "expression": [
                { "name": "default", "asset_x_pos": 2, "asset_y_pos": 0 },
                { "name": "happy", "asset_x_pos": 3, "asset_y_pos": 1 }
            ]
        }
    },
    "retronomicon-jrpg": { "class": "reporter" }
})json";

struct CaptureErrors {
    CaptureErrors() : m_previous(std::cerr.rdbuf(m_stream.rdbuf())) {}
    ~CaptureErrors() { std::cerr.rdbuf(m_previous); }
    std::string text() const { return m_stream.str(); }

private:
    std::ostringstream m_stream;
    std::streambuf* m_previous;
};

struct Folder {
    Folder() {
        std::filesystem::remove_all(path);
        std::filesystem::create_directories(path / "characters");
    }
    ~Folder() { std::filesystem::remove_all(path); }
    std::string write(const std::string& name, const std::string& content) const {
        std::ofstream(path / name) << content;
        return (path / name).string();
    }
    std::filesystem::path path = std::filesystem::temp_directory_path() / "retronomicon-character-test";
};

} // namespace

TEST_CASE("CharacterLoader reads names and portrait rectangles", "[character]") {
    const auto character = CharacterLoader::loadFromString(jenna);
    REQUIRE(character.id == "jenna");
    REQUIRE(character.displayName == "Jenna");

    CaptureErrors errors;
    const auto* happy = character.findPortrait("happy");
    REQUIRE(happy);
    REQUIRE(happy->image == "asset/tachi/reporter.png");
    REQUIRE(happy->x == 3 * 512);
    REQUIRE(happy->y == 630);
    REQUIRE(happy->width == 512);
    REQUIRE(happy->height == 630);
    REQUIRE(character.findPortrait("")->x == 2 * 512);
    REQUIRE(errors.text().empty());
}

TEST_CASE("A missing expression uses the default portrait and says so", "[character]") {
    auto character = CharacterLoader::loadFromString(jenna);
    {
        CaptureErrors errors;
        const auto* portrait = character.findPortrait("neutral");
        REQUIRE(portrait);
        REQUIRE(portrait->x == 2 * 512);
        REQUIRE(errors.text() == "[Character] 'jenna' has no 'neutral' portrait, using 'default'\n");
    }
    character.portraits.erase("default");
    CaptureErrors errors;
    REQUIRE_FALSE(character.findPortrait("neutral"));
    REQUIRE_FALSE(errors.text().empty());
}

TEST_CASE("A character without a conversation section has no portraits", "[character]") {
    const auto character = CharacterLoader::loadFromString(R"({"id": "porter"})");
    REQUIRE(character.displayName == "porter");
    REQUIRE(character.portraits.empty());
}

TEST_CASE("CharacterLoader rejects invalid characters", "[character]") {
    const auto sprite = [](const std::string& size, const std::string& expressions) {
        return R"({"id": "a", "retronomicon-conversation": {"sprite": {"filepath": "a.png", )" + size +
               R"(, "expression": [)" + expressions + "]}}}";
    };
    const std::string size = R"("width": 8, "height": 8)";
    const std::string good = R"({"name": "default", "asset_x_pos": 0, "asset_y_pos": 0})";
    REQUIRE_NOTHROW(CharacterLoader::loadFromString(sprite(size, good)));
    REQUIRE_THROWS(CharacterLoader::loadFromString("{}"));
    REQUIRE_THROWS(CharacterLoader::loadFromString(R"({"id": ""})"));
    REQUIRE_THROWS(CharacterLoader::loadFromString(sprite(R"("width": 0, "height": 8)", good)));
    REQUIRE_THROWS(CharacterLoader::loadFromString(sprite(size, good + "," + good)));
    REQUIRE_THROWS(CharacterLoader::loadFromString(
        sprite(size, R"({"name": "default", "asset_x_pos": -1, "asset_y_pos": 0})")));
}

TEST_CASE("CharacterLoader loads a catalog relative to a folder", "[character]") {
    Folder folder;
    folder.write("characters/jenna.json", jenna);
    const std::string entry = R"({"id": "jenna", "file": "characters/jenna.json"})";
    const auto load = [&](const std::string& entries) {
        const auto path = folder.write("characters.json", R"({"characters": [)" + entries + "]}");
        return CharacterLoader::loadCatalog(path, folder.path.string());
    };

    const auto characters = load(entry);
    REQUIRE(characters.size() == 1);
    REQUIRE(characters.at("jenna").displayName == "Jenna");
    REQUIRE_THROWS(load(entry + "," + entry));
    REQUIRE_THROWS(load(R"({"id": "miho", "file": "characters/jenna.json"})"));
    REQUIRE_THROWS(load(R"({"id": "miho", "file": "characters/miho.json"})"));
    REQUIRE_THROWS(CharacterLoader::loadCatalog((folder.path / "missing.json").string()));
}
