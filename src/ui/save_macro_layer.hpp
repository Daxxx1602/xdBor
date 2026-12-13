#pragma once
#include "../includes.hpp"

class SaveMacroLayer : public geode::Popup {

    TextInput* authorInput = nullptr;
    TextInput* descInput = nullptr;
    TextInput* nameInput = nullptr;

    CCMenuItemSpriteExtra* leftArrow = nullptr;
    CCMenuItemSpriteExtra* rightArrow = nullptr;
    CCLabelBMFont* formatLabel = nullptr;
    MacroFormat selectedFormat = MacroFormat::GDR2;
    MacroFormat defaultFormat = MacroFormat::GDR2;

    void updateFormatLabel() {
        const char* prefix = selectedFormat == defaultFormat ? "Default" : "Format";
        const char* format = selectedFormat == MacroFormat::GDR2 ? "GDR2" :
                             selectedFormat == MacroFormat::GDR ? "GDR" : "JSON";
        formatLabel->setString(fmt::format("{}: {}", prefix, format).c_str());
    }

    void onPreviousFormat(CCObject*) {
        int value = static_cast<int>(selectedFormat);
        selectedFormat = static_cast<MacroFormat>((value + 2) % 3);
        updateFormatLabel();
    }

    void onNextFormat(CCObject*) {
        int value = static_cast<int>(selectedFormat);
        selectedFormat = static_cast<MacroFormat>((value + 1) % 3);
        updateFormatLabel();
    }

private:

    bool setup() {
        defaultFormat = Macro::getDefaultFormat();
        selectedFormat = defaultFormat;
        Utils::setBackgroundColor(m_bgSprite);

        setTitle("Save Macro");

        cocos2d::CCPoint offset = (CCDirector::sharedDirector()->getWinSize() - m_mainLayer->getContentSize()) / 2;
        m_mainLayer->setPosition(m_mainLayer->getPosition() - offset);
        m_closeBtn->setPosition(m_closeBtn->getPosition() + offset);
        m_bgSprite->setPosition(m_bgSprite->getPosition() + offset);
        m_title->setPosition(m_title->getPosition() + offset);

        CCMenu* menu = CCMenu::create();
        m_mainLayer->addChild(menu);

        authorInput = TextInput::create(104, "Author", "chatFont.fnt");
        authorInput->setPosition({ 61, 42 });
        authorInput->setString(GJAccountManager::sharedState()->m_username.c_str());
        menu->addChild(authorInput);

        CCLabelBMFont* lbl = CCLabelBMFont::create("(optional)", "chatFont.fnt");
        lbl->setPosition({ 61, 20 });
        lbl->setOpacity(73);
        lbl->setScale(0.575);
        menu->addChild(lbl);

        nameInput = TextInput::create(104, "Name", "chatFont.fnt");
        nameInput->setPosition({ -61, 42 });

        nameInput->setString(Global::get().macro.levelInfo.name);

        menu->addChild(nameInput);

        descInput = TextInput::create(226, "Description (optional)", "chatFont.fnt");
        descInput->setPositionY(-8);
        menu->addChild(descInput);

        ButtonSprite* spr = ButtonSprite::create("Save");
        spr->setScale(0.725f);
        CCMenuItemSpriteExtra* btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(SaveMacroLayer::onSave));
        btn->setPositionY(-56);
        menu->addChild(btn);

        CCSprite* leftSprite = CCSprite::createWithSpriteFrameName("navArrowBtn_001.png");
        leftSprite->setFlipX(true);
        leftSprite->setScale(0.4f);
        leftArrow = CCMenuItemSpriteExtra::create(
            leftSprite, this, menu_selector(SaveMacroLayer::onPreviousFormat));
        leftArrow->setPosition({ -112, -83 });
        menu->addChild(leftArrow);

        formatLabel = CCLabelBMFont::create("", "chatFont.fnt");
        formatLabel->setPosition({ 0, -87 });
        formatLabel->setScale(0.55f);
        formatLabel->setOpacity(180);
        menu->addChild(formatLabel);

        CCSprite* rightSprite = CCSprite::createWithSpriteFrameName("navArrowBtn_001.png");
        rightSprite->setScale(0.4f);
        rightArrow = CCMenuItemSpriteExtra::create(
            rightSprite, this, menu_selector(SaveMacroLayer::onNextFormat));
        rightArrow->setPosition({ 112, -83 });
        menu->addChild(rightArrow);

        updateFormatLabel();

        return true;
    }

public:

    STATIC_CREATE(SaveMacroLayer, 285, 210)
    
    static void open() {
        if (Global::get().macro.inputs.empty())
            return FLAlertLayer::create("Save Macro", "You can't save an <cl>empty</c> macro.", "Ok")->show();

        asp::fs::Path path = Mod::get()->getSettingValue<asp::fs::Path>("macros_folder");

        if (!path.exists()) {
            if (!utils::file::createDirectoryAll(path).isOk())
                return FLAlertLayer::create("Error", ("There was an error getting the folder \"" + path.string() + "\". ID: 10").c_str(), "Ok")->show();
        }

        SaveMacroLayer* layerReal = create();
        layerReal->m_noElasticity = true;
        layerReal->show();
    }

    void onSave(CCObject*) {
        std::string macroName = nameInput->getString();
        if (macroName == "")
            return FLAlertLayer::create("Save Macro", "Give a <cl>name</c> to the macro.", "Ok")->show();

        asp::fs::Path path = Mod::get()->getSettingValue<asp::fs::Path>("macros_folder") / macroName;
        std::string author = authorInput->getString();
        std::string desc = descInput->getString();

        int result = Macro::save(author, desc, path.string(), selectedFormat);

        if (result != 0)
            return FLAlertLayer::create("Error", "There was an error saving the macro. ID: " + std::to_string(result), "Ok")->show();

        this->keyBackClicked();
        Notification::create("Macro Saved", NotificationIcon::Success)->show();
    }

};