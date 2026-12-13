#pragma once

#include <Geode/Geode.hpp>
#include <Geode/Prelude.hpp>
#include <Geode/ui/SliderNode.hpp>

using namespace geode::prelude;

class RenderSettingsLayer : public geode::Popup {

  public:
    SliderNode* sfxSlider = nullptr;
    SliderNode* musicSlider = nullptr;
    TextInput *fadeInInput = nullptr;
    TextInput *fadeOutInput = nullptr;
    TextInput *extensionInput = nullptr;

    TextInput *argsInput = nullptr;
    TextInput *audioArgsInput = nullptr;
    TextInput *secondsInput = nullptr;
    TextInput *videoArgsInput = nullptr;

    Mod *mod = nullptr;

  private:
    bool init() override;

  public:
    ~RenderSettingsLayer() override {
        if (argsInput) {
            argsInput->unfocus();
            argsInput
        }
        if (audioArgsInput) {
            audioArgsInput->unfocus();
            audioArgsInput
        }
        if (secondsInput) {
            secondsInput->unfocus();
            secondsInput
        }
        if (videoArgsInput) {
            videoArgsInput->unfocus();
            videoArgsInput
        }
    }

    static RenderSettingsLayer* create() {
        auto* layer = new RenderSettingsLayer();
        if (layer && layer->init()) {
            layer->autorelease();
            return layer;
        }
        delete layer;
        return nullptr;
    }

    void close(CCObject *) { keyBackClicked(); }

    void textChanged(TextInput* node);
    void onSlider(CCObject *);
    void onDefaults(CCObject *);
    void showInfoPopup(CCObject *);
};
