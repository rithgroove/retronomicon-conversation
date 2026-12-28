#pragma once

#include "retronomicon/conversation/character.h"
#include "retronomicon/conversation/conversation_document.h"
#include "retronomicon/conversation/conversation_state.h"

#include "retronomicon/asset/font_asset.h"
#include "retronomicon/asset/image_asset.h"
#include "retronomicon/component/menu_list_component.h"
#include "retronomicon/component/text_label_component.h"
#include "retronomicon/engine/game_engine.h"
#include "retronomicon/graphics/color.h"
#include "retronomicon/manager/texture_manager.h"
#include "retronomicon/scene/scene.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace retronomicon::conversation {

/// The look of a DialogueScene. Sizes are in drawing units.
struct DialogueStyle {
    std::shared_ptr<asset::FontAsset> font;
    std::string panelImage;   ///< Nine-slice image for the text box and the choices.
    int panelBorder = 16;     ///< Border of the nine-slice image.
    int margin = 16;          ///< Gap between the text box and the screen.
    int padding = 18;         ///< Gap between the text and its box.
    int boxHeight = 160;
    graphics::Color textColor = graphics::Color::White();
    graphics::Color speakerColor = graphics::Color(1.0f, 0.85f, 0.4f, 1.0f);
    graphics::Color selectedColor = graphics::Color(1.0f, 0.85f, 0.4f, 1.0f);
};

/**
 * Plays a conversation with a background, a portrait, a text box and choices.
 *
 * "confirm" shows the next node or takes the selected choice, "up" and "down" select a
 * choice, and "cancel" leaves. InputMap::bindMenuActions() binds keys to them.
 *
 * - A node without a background keeps the previous one.
 * - A node without a speaker shows no name and no portrait.
 * - Actions run once when their node appears. `music` loops the file in `value`, or stops
 *   the music if `value` is empty. `sound` plays the file in `value` once.
 *
 * A missing image or sound prints a diagnostic and the conversation goes on. Every start
 * begins at the first node.
 */
class DialogueScene : public scene::Scene {
public:
    /**
     * @param root Folder that every image and sound path starts from.
     *
     * Throws std::runtime_error if the document has broken links.
     */
    DialogueScene(std::shared_ptr<engine::GameEngine> engine,
                  std::shared_ptr<manager::TextureManager> textures,
                  ConversationDocument document,
                  CharacterMap characters,
                  DialogueStyle style,
                  std::string root = ".");

    /// Called once per visit, after the last node or when the player leaves.
    void setOnClosed(std::function<void()> callback) { m_onClosed = std::move(callback); }

    void start() override;
    void update(float dt) override;
    void shutdown() override;

    /// The node on screen, or nullptr when closed.
    const ConversationNode* currentNode() const { return m_state ? m_state->current() : nullptr; }

    /// The ID of the background on screen.
    const std::string& currentBackground() const { return m_background; }

    /// The portrait on screen, or nullptr.
    const Portrait* currentPortrait() const { return m_portrait; }

    /// The choices on screen. Null while there are none.
    std::shared_ptr<component::MenuListComponent> choices() const { return m_choices; }

private:
    using EntityPtr = std::shared_ptr<entity::Entity>;

    void showNode();
    void showBackground(const std::string& id);
    void showPortrait(const ConversationNode& node);
    void showText(const ConversationNode& node);
    void showChoices(const ConversationNode& node);
    void runActions(const ConversationNode& node);
    void close();

    EntityPtr addPanel(const EntityPtr& parent, float x, float y, int width, int height);
    std::shared_ptr<component::TextLabelComponent> addLabel(
        const EntityPtr& parent, float x, float y, const graphics::Color& color);
    std::shared_ptr<asset::ImageAsset> loadImage(const std::string& path);
    std::string resolve(const std::string& path) const;

    std::weak_ptr<engine::GameEngine> m_engine; // The engine owns the scenes.
    std::shared_ptr<manager::TextureManager> m_textures;
    ConversationDocument m_document;
    CharacterMap m_characters;
    DialogueStyle m_style;
    std::string m_root;
    std::function<void()> m_onClosed;

    // Images stay loaded between nodes and visits. A failed one is stored as null.
    std::unordered_map<std::string, std::shared_ptr<asset::ImageAsset>> m_images;

    std::optional<ConversationState> m_state;
    std::string m_background;
    const Portrait* m_portrait = nullptr;
    bool m_playsMusic = false;

    // Fixed order, so the text box always draws over the portrait and background.
    EntityPtr m_backgroundSlot;
    EntityPtr m_portraitSlot;
    EntityPtr m_choiceSlot;
    std::shared_ptr<component::TextLabelComponent> m_speakerLabel;
    std::shared_ptr<component::TextLabelComponent> m_textLabel;
    std::shared_ptr<component::MenuListComponent> m_choices;
};

} // namespace retronomicon::conversation
