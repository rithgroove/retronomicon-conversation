#include "retronomicon/component/bound_component.h"
#include "retronomicon/component/transform_component.h"
#include "retronomicon/conversation/conversation_loader.h"
#include "retronomicon/conversation/dialogue_scene.h"
#include "retronomicon/graphics/texture/texture_manager.h"

#include <catch2/catch_test_macros.hpp>

#include <iostream>
#include <memory>
#include <sstream>
#include <string>

namespace {
using namespace retronomicon;
using conversation::ConversationLoader;
using conversation::DialogueScene;

class Renderer : public graphics::renderer::IRenderer {
public:
    void init() override {}
    void clear() override {}
    void show() override {}
    void shutdown() override {}
    void render(graphics::TexturePtr, const math::Vec2&, const math::Vec2&, float, float) override {}
    void renderQuad(graphics::TexturePtr, const math::Rect&, const math::Rect&, float, float,
                    const graphics::Color&) override {}
    int getWidth() const override { return 320; }
    int getHeight() const override { return 240; }
};

class NoTextures : public graphics::ITextureFactory {
public:
    graphics::TexturePtr createTexture(std::shared_ptr<asset::ImageAsset>) override { return nullptr; }
    graphics::TexturePtr createTexture(std::shared_ptr<asset::FontAsset>) override { return nullptr; }
};

class Font : public asset::FontAsset {
public:
    Font() : FontAsset("test", 10) {
        for (char c = 32; c < 127; ++c) {
            auto& glyph = glyphTable()[c];
            glyph.width = glyph.height = glyph.bearingY = glyph.advanceX = 10;
        }
    }
    bool load() override { return true; }
    void unload() override {}
    bool isLoaded() const noexcept override { return true; }
};

struct Fixture {
    std::shared_ptr<DialogueScene> make(const std::string& story, bool font = true) {
        conversation::DialogueStyle style;
        if (font) style.font = std::make_shared<Font>();
        style.panelImage = "missing-panel.png";
        return std::make_shared<DialogueScene>(engine, textures, ConversationLoader::loadFromString(story),
                                               conversation::CharacterMap{}, style, "nowhere");
    }

    NoTextures factory;
    std::shared_ptr<graphics::TextureManager> textures = std::make_shared<graphics::TextureManager>(factory);
    std::shared_ptr<engine::GameEngine> engine = std::make_shared<engine::GameEngine>(
        std::make_shared<manager::RenderManager>(std::make_shared<Renderer>()),
        std::make_shared<scene::SceneManager>());
};

std::size_t count(const std::string& text, const std::string& part) {
    std::size_t found = 0;
    for (auto at = text.find(part); at != std::string::npos; at = text.find(part, at + 1)) ++found;
    return found;
}
} // namespace

TEST_CASE_METHOD(Fixture, "DialogueScene rejects a broken story or a missing font", "[dialogue]") {
    REQUIRE_THROWS(make(R"({"nodes": {"start": {"next": "nowhere"}}})"));
    REQUIRE_THROWS(make(R"({"start": "a", "nodes": {"b": {}}})"));
    REQUIRE_THROWS(make(R"({"nodes": {"start": {}}})", false));
    REQUIRE_NOTHROW(make(R"({"nodes": {"start": {}}})"));
}

TEST_CASE_METHOD(Fixture, "DialogueScene reports missing files and keeps going", "[dialogue]") {
    const auto scene = make(R"json({
        "background": {"room": "missing-room.png"},
        "nodes": {"start": {
            "speaker": "Porter", "background": "room", "text": "Hello.",
            "choices": [{"text": "Stay", "next": "start"}],
            "actions": [{"type": "music", "value": "a.ogg"}, {"type": "sound", "value": "b.ogg"},
                        {"type": "dance"}]
        }}
    })json");
    engine->registerScene("story", scene);

    std::ostringstream errors;
    auto* previous = std::cerr.rdbuf(errors.rdbuf());
    for (int visit = 0; visit < 2; ++visit) { // There is no audio player.
        engine->changeScene("story");
        engine->tick(0.016f);
    }
    std::cerr.rdbuf(previous);

    REQUIRE(scene->currentNode());
    REQUIRE(scene->currentBackground() == "room");
    REQUIRE(scene->choices()->getItemCount() == 1);
    // Each missing image is reported once, not on every use.
    REQUIRE(count(errors.str(), "missing-room.png") == 1);
    REQUIRE(count(errors.str(), "missing-panel.png") == 1);
    REQUIRE(count(errors.str(), "unknown action 'dance'") == 2);
}

TEST_CASE_METHOD(Fixture, "DialogueScene warns about text that does not fit", "[dialogue]") {
    const auto scene = make(R"({"nodes": {"start": {"text": ")" + std::string(600, 'a') + R"("}}})");
    engine->registerScene("story", scene);
    std::ostringstream errors;
    auto* previous = std::cerr.rdbuf(errors.rdbuf());
    engine->changeScene("story");
    std::cerr.rdbuf(previous);
    REQUIRE(count(errors.str(), "'start' does not fit") == 1);
}

TEST_CASE_METHOD(Fixture, "DialogueScene gives every line of text its own row", "[dialogue]") {
    const auto scene = make(R"json({"nodes": {"start": {"speaker": "Porter", "text": "Well?",
        "choices": [{"text": "Yes", "next": "start"}, {"text": "No", "next": "start"}]}}})json");
    engine->registerScene("story", scene);
    std::ostringstream errors; // The panel image is missing.
    auto* previous = std::cerr.rdbuf(errors.rdbuf());
    engine->changeScene("story");
    std::cerr.rdbuf(previous);

    // The text box holds the speaker and the text. The other panel holds the choices.
    const auto choices = scene->choices()->getOwner();
    const auto box = scene->getChildren().at(2);
    REQUIRE(box->getName() == "panel");
    for (const auto& panel : {box, choices}) {
        const auto rows = panel->getChildren();
        REQUIRE(rows.size() == 2);
        const auto y = [&](int i) { return rows[i]->getComponent<component::TransformComponent>()->getY(); };
        REQUIRE(y(1) - y(0) >= 10); // The font is 10 units tall.
        REQUIRE(panel->getComponent<component::BoundComponent>()->getHeight() >= y(1) + 10);
    }
}
