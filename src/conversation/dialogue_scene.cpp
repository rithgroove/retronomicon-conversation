#include "retronomicon/conversation/dialogue_scene.h"

#include "retronomicon/animation/animation_clip.h"
#include "retronomicon/asset/text_layout.h"
#include "retronomicon/component/animation_component.h"
#include "retronomicon/component/bound_component.h"
#include "retronomicon/component/nine_slice_panel_component.h"
#include "retronomicon/component/sprite_component.h"
#include "retronomicon/component/transform_component.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace retronomicon::conversation {
namespace {

using namespace retronomicon::component;
using retronomicon::entity::Entity;

constexpr float lineSpacing = 1.5f; // Rows of choices, in line heights

void clearChildren(const std::shared_ptr<Entity>& entity) {
    for (const auto& child : entity->getChildren()) entity->removeChildEntity(child);
}

int lineHeight(const asset::FontAsset& font) {
    return static_cast<int>(asset::layoutText(font, " ", 0.0f, 0.0f).height);
}

} // namespace

DialogueScene::DialogueScene(std::shared_ptr<engine::GameEngine> engine,
                             std::shared_ptr<manager::TextureManager> textures,
                             ConversationDocument document,
                             CharacterMap characters,
                             DialogueStyle style,
                             std::string root)
    : Scene("DialogueScene")
    , m_engine(engine)
    , m_textures(std::move(textures))
    , m_document(std::move(document))
    , m_characters(std::move(characters))
    , m_style(std::move(style))
    , m_root(std::move(root)) {
    if (!m_style.font) throw std::runtime_error("DialogueScene needs a font");
    std::string problems;
    for (const auto& issue : m_document.validate()) problems += "\n - " + issue.message;
    if (!problems.empty()) throw std::runtime_error("invalid conversation:" + problems);
}

void DialogueScene::start() {
    const auto engine = m_engine.lock();
    if (!engine) return;
    const int width = engine->getRenderingServer()->getWidth();
    const int height = engine->getRenderingServer()->getHeight();

    m_backgroundSlot = std::make_shared<Entity>("background");
    m_portraitSlot = std::make_shared<Entity>("portrait");
    m_choiceSlot = std::make_shared<Entity>("choices");
    addChildEntity(m_backgroundSlot);
    addChildEntity(m_portraitSlot);

    const int boxWidth = width - 2 * m_style.margin;
    const auto box = addPanel(shared_from_this(), m_style.margin,
                              height - m_style.margin - m_style.boxHeight, boxWidth, m_style.boxHeight);
    m_speakerLabel = addLabel(box, m_style.padding, m_style.padding, m_style.speakerColor);
    m_textLabel = addLabel(box, m_style.padding,
                           m_style.padding + lineHeight(*m_style.font) * lineSpacing, m_style.textColor);
    m_textLabel->setMaxWidth(boxWidth - 2 * m_style.padding);
    addChildEntity(m_choiceSlot);

    Scene::start();
    m_isActive = true;
    m_state.emplace(m_document);
    showNode();
}

void DialogueScene::update(float dt) {
    Scene::update(dt);
    const auto engine = m_engine.lock();
    if (!engine) return;
    if (const auto audio = engine->getAudioPlayer()) audio->update();
    if (!currentNode()) return;

    const auto input = engine->getInputState();
    const auto pressed = [&](const char* action) { return input->wasActionJustPressed(action); };
    if (pressed("cancel")) {
        close();
    } else if (const auto choices = m_choices) {
        // Not a MenuSystem, because one press must not both open and take a choice.
        if (pressed("up")) choices->selectPrevious();
        if (pressed("down")) choices->selectNext();
        if (pressed("confirm") && m_state->choose(choices->getSelected())) showNode();
    } else if (pressed("confirm")) {
        if (m_state->advance()) showNode();
        else close();
    }
}

void DialogueScene::shutdown() {
    if (m_playsMusic) {
        if (const auto engine = m_engine.lock(); engine && engine->getAudioPlayer()) {
            engine->getAudioPlayer()->stopMusic();
        }
        m_playsMusic = false;
    }
    m_state.reset();
    m_background.clear();
    m_portrait = nullptr;
    m_choices.reset();
    m_speakerLabel.reset();
    m_textLabel.reset();
    m_backgroundSlot.reset();
    m_portraitSlot.reset();
    m_choiceSlot.reset();
    Scene::shutdown();
}

void DialogueScene::close() {
    m_state.reset();
    // Copy the callback, because it may replace itself.
    const auto callback = m_onClosed;
    if (callback) callback();
}

void DialogueScene::showNode() {
    const auto& node = *m_state->current();
    if (!node.background.empty() && node.background != m_background) showBackground(node.background);
    showPortrait(node);
    showText(node);
    showChoices(node);
    runActions(node);
}

void DialogueScene::showBackground(const std::string& id) {
    m_background = id;
    clearChildren(m_backgroundSlot);
    const auto image = loadImage(m_document.getBackgrounds().at(id));
    const auto engine = m_engine.lock();
    if (!image || !engine) return;
    const int width = engine->getRenderingServer()->getWidth();
    const int height = engine->getRenderingServer()->getHeight();

    auto entity = std::make_shared<Entity>(id);
    m_backgroundSlot->addChildEntity(entity);
    entity->addComponent<TransformComponent>(width / 2.0f, height / 2.0f);
    entity->addComponent<BoundComponent>(width, height)->setScaleMode(ScaleMode::Cover);
    entity->addComponent<SpriteComponent>(image)->generateTexture(m_textures);
    entity->start();
}

void DialogueScene::showPortrait(const ConversationNode& node) {
    const auto speaker = m_characters.find(node.speaker);
    const auto* portrait = speaker == m_characters.end()
        ? nullptr
        : speaker->second.findPortrait(node.expression);
    if (portrait == m_portrait) return;
    m_portrait = portrait;
    clearChildren(m_portraitSlot);
    if (!portrait) return;
    const auto image = loadImage(portrait->image);
    const auto engine = m_engine.lock();
    if (!image || !engine) return;

    // Stand at the bottom of the screen, behind the text box.
    const int width = engine->getRenderingServer()->getWidth();
    const int height = engine->getRenderingServer()->getHeight();
    const float scale = height * 0.9f / portrait->height;
    auto entity = std::make_shared<Entity>(node.speaker);
    m_portraitSlot->addChildEntity(entity);
    entity->addComponent<TransformComponent>(width / 2.0f, height, 0.0f, scale, scale)->setAnchor(0.5f, 1.0f);
    // A clip with one frame crops the expression from the image.
    const std::vector<animation::AnimationFrame> frames{
        {portrait->x, portrait->y, portrait->width, portrait->height, 1.0f}};
    entity->addComponent<AnimationComponent>(
        std::make_shared<animation::AnimationClip>(frames, node.expression, true));
    entity->addComponent<SpriteComponent>(image)->generateTexture(m_textures);
    entity->start();
}

void DialogueScene::showText(const ConversationNode& node) {
    const auto speaker = m_characters.find(node.speaker);
    m_speakerLabel->setText(speaker == m_characters.end() ? node.speaker : speaker->second.displayName);
    m_textLabel->setText(node.text);

    const auto engine = m_engine.lock();
    if (!engine) return;
    const float width = engine->getRenderingServer()->getWidth() - 2.0f * (m_style.margin + m_style.padding);
    const float room = m_style.boxHeight - 2.0f * m_style.padding - lineHeight(*m_style.font) * lineSpacing;
    if (asset::layoutText(*m_style.font, node.text, width, 0.0f).height > room) {
        std::cerr << "[DialogueScene] The text of '" << node.id << "' does not fit its box\n";
    }
}

void DialogueScene::showChoices(const ConversationNode& node) {
    m_choices.reset();
    clearChildren(m_choiceSlot);
    const auto engine = m_engine.lock();
    if (node.choices.empty() || !engine) return;

    float textWidth = 0.0f;
    for (const auto& choice : node.choices) {
        textWidth = std::max(textWidth, asset::layoutText(*m_style.font, choice.text, 0.0f, 0.0f).width);
    }
    const float row = lineHeight(*m_style.font) * lineSpacing;
    const int width = static_cast<int>(textWidth) + 2 * m_style.padding;
    const int height = static_cast<int>(row * node.choices.size()) + 2 * m_style.padding;
    const auto* server = engine->getRenderingServer();

    // Centered, just above the text box.
    const auto panel = addPanel(m_choiceSlot, (server->getWidth() - width) / 2.0f,
                                server->getHeight() - 1.5f * m_style.margin - m_style.boxHeight - height,
                                width, height);
    auto choices = panel->addComponent<MenuListComponent>();
    choices->setColors(std::make_shared<graphics::Color>(m_style.textColor),
                       std::make_shared<graphics::Color>(m_style.selectedColor));
    float y = m_style.padding;
    for (const auto& choice : node.choices) {
        const auto label = addLabel(panel, m_style.padding, y, m_style.textColor);
        label->setText(choice.text);
        choices->addItem(label);
        y += row;
    }
    m_choiceSlot->start();
    m_choices = std::move(choices);
}

void DialogueScene::runActions(const ConversationNode& node) {
    const auto engine = m_engine.lock();
    const auto audio = engine ? engine->getAudioPlayer() : nullptr;
    for (const auto& action : node.actions) {
        if (action.type == "music") {
            if (!audio) continue;
            if (action.value.empty()) audio->stopMusic();
            else audio->playMusic(resolve(action.value));
            m_playsMusic = !action.value.empty();
        } else if (action.type == "sound") {
            if (audio && audio->loadSoundEffect(action.value, resolve(action.value))) {
                audio->playSoundEffect(action.value);
            }
        } else {
            std::cerr << "[DialogueScene] '" << node.id << "' has an unknown action '" << action.type << "'\n";
        }
    }
}

DialogueScene::EntityPtr DialogueScene::addPanel(const EntityPtr& parent, float x, float y,
                                                 int width, int height) {
    auto entity = std::make_shared<Entity>("panel");
    parent->addChildEntity(entity);
    entity->addComponent<TransformComponent>(x, y)->setAnchor(0, 0);
    entity->addComponent<BoundComponent>(width, height);
    if (const auto image = loadImage(m_style.panelImage)) {
        auto panel = entity->addComponent<NineSlicePanelComponent>(image);
        const int border = m_style.panelBorder;
        panel->setSlices(border, border, border, border);
        panel->setSize(width, height);
        panel->generateTexture(m_textures);
    }
    return entity;
}

std::shared_ptr<TextLabelComponent> DialogueScene::addLabel(
    const EntityPtr& parent, float x, float y, const graphics::Color& color) {
    auto entity = std::make_shared<Entity>("label");
    parent->addChildEntity(entity);
    entity->addComponent<TransformComponent>(x, y)->setAnchor(0, 0);
    auto label = entity->addComponent<TextLabelComponent>(m_style.font, std::make_shared<graphics::Color>(color));
    label->generateTexture(m_textures);
    return label;
}

std::shared_ptr<asset::ImageAsset> DialogueScene::loadImage(const std::string& path) {
    if (path.empty()) return nullptr;
    const auto [entry, added] = m_images.try_emplace(path);
    if (added) {
        try {
            entry->second = std::make_shared<asset::ImageAsset>(resolve(path));
        } catch (const std::exception& error) {
            std::cerr << "[DialogueScene] " << resolve(path) << ": " << error.what() << '\n';
        }
    }
    return entry->second;
}

std::string DialogueScene::resolve(const std::string& path) const {
    return (std::filesystem::path(m_root) / path).string();
}

} // namespace retronomicon::conversation
