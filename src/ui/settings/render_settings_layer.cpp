#include "render_settings_layer.hpp"
#include "../layers/record_layer.hpp"

void RenderSettingsLayer::textChanged(TextInput* node) {

    if (secondsInput->getString() != "" && node == secondsInput) {
        std::string value = secondsInput->getString();
        if (value == ".")
            secondsInput->setString("0.");
        else if (std::count(value.begin(), value.end(), '.') == 2)
            return secondsInput->setString(
                mod->getSavedValue<std::string>("render_seconds_after").c_str());
    }

    mod->setSavedValue("render_seconds_after", std::string(secondsInput->getString()));
    mod->setSavedValue("render_args", std::string(argsInput->getString()));
    mod->setSavedValue("render_audio_args", std::string(audioArgsInput->getString()));
    mod->setSavedValue("render_video_args", std::string(videoArgsInput->getString()));
    mod->setSavedValue("render_fade_in_time", std::string(fadeInInput->getString()));
    mod->setSavedValue("render_fade_out_time", std::string(fadeOutInput->getString()));
    mod->setSavedValue("render_file_extension", std::string(extensionInput->getString()));
}

void RenderSettingsLayer::onDefaults(CCObject*) {
    geode::createQuickPopup(
        "Restore",
        "<cr>Restore</c> default render settings?",
        "Cancel",
        "Yes",
        [this](auto, bool btn2) {
            if (!btn2)
                return;
            auto& bot = Bot::get();

#ifndef GEODE_IS_IOS
            if (!Renderer::shouldUseAPI()) {
#endif
                bot.mod->setSavedValue("render_args", std::string("-pix_fmt yuv420p"));
                bot.mod->setSavedValue("render_audio_args", std::string(""));
#ifndef GEODE_IS_IOS
            }
#endif
            bot.mod->setSavedValue("render_video_args",
                                 std::string("colorspace=all=bt709:iall=bt470bg:fast=1"));
            bot.mod->setSavedValue("render_only_song", false);
            bot.mod->setSavedValue("render_music_volume", 1.0);
            bot.mod->setSavedValue("render_sfx_volume", 1.0);
            bot.mod->setSavedValue("render_file_extension", std::string(".mp4"));
            bot.mod->setSavedValue("render_fade_in", false);
            bot.mod->setSavedValue("render_fade_out", false);
            bot.mod->setSavedValue("render_fade_in_time", geode::utils::numToString(2));
            bot.mod->setSavedValue("render_fade_out_time", geode::utils::numToString(2));
            bot.mod->setSavedValue("render_hide_endscreen", false);
            bot.mod->setSavedValue("render_hide_levelcomplete", false);

            auto children = CCScene::get()->getChildrenExt();
            for (auto obj : children) {
                if (auto layer = typeinfo_cast<RecordLayer*>(obj)) {
                    layer->onClose(nullptr);
                    break;
                }
            }

            this->keyBackClicked();
            static_cast<RecordLayer*>(Bot::get().layer)->openMenu(true);
            RenderSettingsLayer* layer = create();
            layer->m_noElasticity = true;
            layer->show();
        });
}

bool RenderSettingsLayer::init() {
    if (!Popup::init(396, 277, Utils::getTexture().c_str()))
        return false;
    setTitle("Render Settings");
#ifndef GEODE_IS_IOS
    bool usingApi = Renderer::shouldUseAPI();
#endif

    cocos2d::CCPoint offset =
        (CCDirector::sharedDirector()->getWinSize() - m_mainLayer->getContentSize()) / 2;
    m_mainLayer->setPosition(m_mainLayer->getPosition() - offset);
    m_closeBtn->setPosition(m_closeBtn->getPosition() + offset);
    m_bgSprite->setPosition(m_bgSprite->getPosition() + offset);
    m_title->setPosition(m_title->getPosition() + offset);

    mod = Mod::get();
    Utils::setBackgroundColor(m_bgSprite);

    if (mod->getSavedValue<std::string>("render_seconds_after") == "")
        mod->setSavedValue("render_seconds_after", geode::utils::numToString(0));

    CCMenu* menu = CCMenu::create();
    m_mainLayer->addChild(menu);
    menu->setPositionX(menu->getPositionX() - 67);

    CCLabelBMFont* lbl = CCLabelBMFont::create("Extra Args:", "bigFont.fnt");
    lbl->setPosition(ccp(-105, 88));
    lbl->setAnchorPoint({0, 0.5});
#ifndef GEODE_IS_IOS
    lbl->setOpacity(usingApi ? 90 : 200);
#else
    lbl->setOpacity(200);
#endif
    lbl->setScale(0.325);
    menu->addChild(lbl);

    argsInput = TextInput::create(170.f, "args", "chatFont.fnt");
    argsInput->setPosition(ccp(41.5f, 87.25f));
    argsInput->setContentSize({139.f, argsInput->getContentSize().height});
    argsInput->setString(mod->getSavedValue<std::string>("render_args"));
    argsInput->setCallback([this](std::string const&) { textChanged(argsInput); });
    argsInput->setFilter(" 0123456789abcdefghijklmnopqrstuvwxyz-_:;.\"\\/[](){}+=<>|!*&'%@");
    argsInput->setPlaceholderColor(ccc4(163, 135, 121, 255));
    argsInput->getPlaceholderLabel()->setAnchorPoint({0.5f, 0.5f});
    argsInput->getPlaceholderLabel()->setOpacity(150);
    argsInput->getContentLabel()->setAnchorPoint({0.5f, 0.5f});
    argsInput->getBGSprite()->setContentHeight(39.f);
#ifndef GEODE_IS_IOS
    argsInput->getBGSprite()->setOpacity(usingApi ? 40 : 75);
#else
    argsInput->getBGSprite()->setOpacity(75);
#endif
    menu->addChild(argsInput);

    lbl = CCLabelBMFont::create("Audio Args:", "bigFont.fnt");
    lbl->setPosition(ccp(-105, 55));
    lbl->setAnchorPoint({0, 0.5});
#ifndef GEODE_IS_IOS
    lbl->setOpacity(usingApi ? 90 : 200);
#else
    lbl->setOpacity(200);
#endif
    lbl->setScale(0.325);
    menu->addChild(lbl);

    audioArgsInput = TextInput::create(165.f, "audio args", "chatFont.fnt");
    audioArgsInput->setPosition(ccp(41.f, 55.25f));
    audioArgsInput->setContentSize({142.25f, audioArgsInput->getContentSize().height});
    audioArgsInput->setString(mod->getSavedValue<std::string>("render_audio_args"));
    audioArgsInput->setCallback([this](std::string const&) { textChanged(audioArgsInput); });
    audioArgsInput->setFilter(" 0123456789abcdefghijklmnopqrstuvwxyz-_:;.\"\\/[](){}+=<>|!*&'%@");
    audioArgsInput->setPlaceholderColor(ccc4(163, 135, 121, 255));
    audioArgsInput->getPlaceholderLabel()->setAnchorPoint({0.5f, 0.5f});
    audioArgsInput->getPlaceholderLabel()->setOpacity(150);
    audioArgsInput->getContentLabel()->setAnchorPoint({0.5f, 0.5f});
    audioArgsInput->getBGSprite()->setContentHeight(39.f);
#ifndef GEODE_IS_IOS
    audioArgsInput->getBGSprite()->setOpacity(usingApi ? 40 : 75);
#else
    audioArgsInput->getBGSprite()->setOpacity(75);
#endif
    menu->addChild(audioArgsInput);

    lbl = CCLabelBMFont::create("Video Args:", "bigFont.fnt");
    lbl->setAnchorPoint({0, 0.5});
#ifndef GEODE_IS_IOS
    lbl->setOpacity(200);
#else
    lbl->setOpacity(200);
#endif
    lbl->setScale(0.325f);
    lbl->setPosition({-105, 24});
    menu->addChild(lbl);

    videoArgsInput = TextInput::create(165.f, "video args", "chatFont.fnt");
    videoArgsInput->setPosition({41.f, 24.25f});
    videoArgsInput->setContentSize({140.25f, videoArgsInput->getContentSize().height});
#ifndef GEODE_IS_IOS
    videoArgsInput->setString(mod->getSavedValue<std::string>("render_video_args"));
#else
    videoArgsInput->setString(mod->getSavedValue<std::string>("render_video_args"));
#endif
    videoArgsInput->setCallback([this](std::string const&) { textChanged(videoArgsInput); });
    videoArgsInput->setFilter(" 0123456789abcdefghijklmnopqrstuvwxyz-_:;.\"\\/[](){}+=<>|!*&'%@");
    videoArgsInput->setPlaceholderColor(ccc4(163, 135, 121, 255));
    videoArgsInput->getPlaceholderLabel()->setAnchorPoint({0.5f, 0.5f});
    videoArgsInput->getPlaceholderLabel()->setOpacity(150);
    videoArgsInput->getContentLabel()->setAnchorPoint({0.5f, 0.5f});
    videoArgsInput->getBGSprite()->setContentHeight(39.f);
#ifndef GEODE_IS_IOS
    videoArgsInput->getBGSprite()->setOpacity(75);
#else
    videoArgsInput->getBGSprite()->setOpacity(75);
#endif
    menu->addChild(videoArgsInput);

    lbl = CCLabelBMFont::create("Render after completion:", "bigFont.fnt");
    lbl->setPosition(ccp(-105, -5));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setOpacity(200);
    lbl->setScale(0.325);
    menu->addChild(lbl);

    secondsInput = TextInput::create(47.f, "sec", "chatFont.fnt");
    secondsInput->setPosition(ccp(64.5f, -6.25f));
    secondsInput->setString(mod->getSavedValue<std::string>("render_seconds_after"));
    secondsInput->setCallback([this](std::string const&) { textChanged(secondsInput); });
    secondsInput->setFilter("0123456789.");
    secondsInput->setMaxCharCount(2);
    secondsInput->setPlaceholderColor(ccc4(163, 135, 121, 255));
    secondsInput->getPlaceholderLabel()->setAnchorPoint({0.5f, 0.5f});
    secondsInput->getPlaceholderLabel()->setOpacity(150);
    secondsInput->getContentLabel()->setAnchorPoint({0.5f, 0.5f});
    secondsInput->setContentSize({30.75f, secondsInput->getContentSize().height});
    secondsInput->getBGSprite()->setContentHeight(41.25f);
    secondsInput->getBGSprite()->setOpacity(75);
    menu->addChild(secondsInput);

    lbl = CCLabelBMFont::create("s", "chatFont.fnt");
    lbl->setPosition(ccp(84, -5));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setScale(0.825);
    menu->addChild(lbl);

    lbl = CCLabelBMFont::create("File Extension:", "bigFont.fnt");
    lbl->setPosition(ccp(110, -5));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setOpacity(200);
    lbl->setScale(0.3f);
    menu->addChild(lbl);

    extensionInput = TextInput::create(46.f, "", "chatFont.fnt");
    extensionInput->setScale(0.8f);
    extensionInput->setPosition(ccp(209, -5));
    extensionInput->setString(
        Mod::get()->getSavedValue<std::string>("render_file_extension").c_str());
    extensionInput->setCallback([this](std::string const&) { textChanged(extensionInput); });
    extensionInput->setFilter("abcdefghijklmnñopqrstuvwxyz0123456789.");
    menu->addChild(extensionInput);

    lbl = CCLabelBMFont::create("Fade In:", "bigFont.fnt");
    lbl->setPosition(ccp(25, -32));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setOpacity(200);
    lbl->setScale(0.325);
    menu->addChild(lbl);

    fadeInInput = TextInput::create(50.f, "s", "bigFont.fnt");
    fadeInInput->setScale(0.5f);
    fadeInInput->setPosition(ccp(100, -32));
    fadeInInput->setString(Mod::get()->getSavedValue<std::string>("render_fade_in_time").c_str());
    fadeInInput->setCallback([this](std::string const&) { textChanged(fadeInInput); });
    fadeInInput->setFilter("0123456789.");
    menu->addChild(fadeInInput);

    CCMenuItemToggler* toggle =
        CCMenuItemExt::createTogglerWithStandardSprites(0.555f, [this](CCMenuItemToggler* sender) {
            static_cast<RecordLayer*>(Bot::get().layer)->toggleSetting(sender);
        });
    toggle->setPosition(ccp(130, -32));
    toggle->toggle(mod->getSavedValue<bool>("render_fade_in"));
    toggle->setID("render_fade_in");
    menu->addChild(toggle);

    lbl = CCLabelBMFont::create("Fade Out:", "bigFont.fnt");
    lbl->setPosition(ccp(25, -58));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setOpacity(200);
    lbl->setScale(0.325);
    menu->addChild(lbl);

    fadeOutInput = TextInput::create(50.f, "s", "bigFont.fnt");
    fadeOutInput->setScale(0.5f);
    fadeOutInput->setPosition(ccp(100, -58));
    fadeOutInput->setString(Mod::get()->getSavedValue<std::string>("render_fade_out_time").c_str());
    fadeOutInput->setCallback([this](std::string const&) { textChanged(fadeOutInput); });
    fadeOutInput->setFilter("0123456789.");
    menu->addChild(fadeOutInput);

    toggle =
        CCMenuItemExt::createTogglerWithStandardSprites(0.555f, [this](CCMenuItemToggler* sender) {
            static_cast<RecordLayer*>(Bot::get().layer)->toggleSetting(sender);
        });
    toggle->setPosition(ccp(130, -58));
    toggle->toggle(mod->getSavedValue<bool>("render_fade_out"));
    toggle->setID("render_fade_out");
    menu->addChild(toggle);

    lbl = CCLabelBMFont::create("Hide Endscreen:", "bigFont.fnt");
    lbl->setPosition(ccp(-105, -32));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setOpacity(200);
    lbl->setScale(0.325);
    menu->addChild(lbl);

    toggle =
        CCMenuItemExt::createTogglerWithStandardSprites(0.555f, [this](CCMenuItemToggler* sender) {
            static_cast<RecordLayer*>(Bot::get().layer)->toggleSetting(sender);
        });
    toggle->setPosition(ccp(0, -32));
    toggle->toggle(mod->getSavedValue<bool>("render_hide_endscreen"));
    toggle->setID("render_hide_endscreen");
    menu->addChild(toggle);

    lbl = CCLabelBMFont::create("Hide Level Complete:", "bigFont.fnt");
    lbl->setPosition(ccp(-105, -58));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setOpacity(200);
    lbl->setScale(0.25);
    menu->addChild(lbl);

    toggle =
        CCMenuItemExt::createTogglerWithStandardSprites(0.555f, [this](CCMenuItemToggler* sender) {
            static_cast<RecordLayer*>(Bot::get().layer)->toggleSetting(sender);
        });
    toggle->setPosition(ccp(0, -58));
    toggle->toggle(mod->getSavedValue<bool>("render_hide_levelcomplete"));
    toggle->setID("render_hide_levelcomplete");
    menu->addChild(toggle);

    lbl = CCLabelBMFont::create("SFX Volume", "goldFont.fnt");
    lbl->setScale(0.475f);
    lbl->setPosition({188, 42});
    menu->addChild(lbl);

    sfxSlider = SliderNode::create([this](SliderNode*, float) { onSlider(nullptr); });
    sfxSlider->setPosition({188, 24});
    sfxSlider->setAnchorPoint({0.5f, 0.5f});
    sfxSlider->setScale(0.545f);
    sfxSlider->setMin(0.f);
    sfxSlider->setMax(1.f);
    sfxSlider->setValue(Mod::get()->getSavedValue<double>("render_sfx_volume"));
    menu->addChild(sfxSlider);

    lbl = CCLabelBMFont::create("Music Volume", "goldFont.fnt");
    lbl->setScale(0.475f);
    lbl->setPosition({188, 87});
    menu->addChild(lbl);

    musicSlider = SliderNode::create([this](SliderNode*, float) { onSlider(nullptr); });
    musicSlider->setPosition({188, 69});
    musicSlider->setAnchorPoint({0.5f, 0.5f});
    musicSlider->setScale(0.545f);
    musicSlider->setMin(0.f);
    musicSlider->setMax(1.f);
    musicSlider->setValue(Mod::get()->getSavedValue<double>("render_music_volume"));
    menu->addChild(musicSlider);

    ButtonSprite* spr = ButtonSprite::create("OK");
    spr->setScale(0.875);
    CCMenuItemSpriteExtra* btn =
        CCMenuItemExt::createSpriteExtra(spr, [this](CCMenuItemSpriteExtra* sender) {
            RenderSettingsLayer::close(sender);
        });
    btn->setPosition(ccp(67, -83));
    menu->addChild(btn);

    spr = ButtonSprite::create("Restore Defaults");
    spr->setScale(0.375f);
    btn = CCMenuItemExt::createSpriteExtra(spr, [this](CCMenuItemSpriteExtra* sender) {
        RenderSettingsLayer::onDefaults(sender);
    });
    btn->setPosition({211, -106});
    menu->addChild(btn);

#ifndef GEODE_IS_IOS
    if (usingApi) {
        argsInput->setEnabled(false);
        argsInput->getPlaceholderLabel()->setOpacity(100);
        audioArgsInput->setEnabled(false);
        audioArgsInput->getPlaceholderLabel()->setOpacity(100);
        extensionInput->setEnabled(false);
        extensionInput->getPlaceholderLabel()->setOpacity(100);
        extensionInput->getBGSprite()->setOpacity(40);

        fadeOutInput->setEnabled(false);
        fadeOutInput->getPlaceholderLabel()->setOpacity(100);
        fadeOutInput->getBGSprite()->setOpacity(40);

        fadeInInput->setEnabled(false);
        fadeInInput->getPlaceholderLabel()->setOpacity(100);
        fadeInInput->getBGSprite()->setOpacity(40);

        sfxSlider->setEnabled(false);
        musicSlider->setEnabled(false);
        sfxSlider->getBar()->setOpacity(100);
        sfxSlider->getGroove()->setOpacity(100);
        sfxSlider->getThumb()->setOpacity(100);
        musicSlider->getBar()->setOpacity(100);
        musicSlider->getGroove()->setOpacity(100);
        musicSlider->getThumb()->setOpacity(100);
    }
#endif

    return true;
}

void RenderSettingsLayer::onSlider(CCObject*) {
  if (!sfxSlider || !musicSlider) return; 
    Mod::get()->setSavedValue("render_sfx_volume", sfxSlider->getValue());
    Mod::get()->setSavedValue("render_music_volume", musicSlider->getValue());
}

void RenderSettingsLayer::showInfoPopup(CCObject*) {
    FLAlertLayer::create("Record Audio",
                         "Records the game's audio and adds it to the video, "
                         "capturing all song and SFX triggers.",
                         "OK")
        ->show();
}
