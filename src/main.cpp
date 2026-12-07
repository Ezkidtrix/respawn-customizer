#include <Geode/Geode.hpp>
#include <Geode/loader/SettingV3.hpp>

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>

#include <Geode/utils/cocos.hpp>
#include <Geode/utils/general.hpp>
#include <arc/time/Sleep.hpp>
#include <asp/time/Duration.hpp>
#include <cvolton.level-id-api/EditorIDs.hpp>

#include <matjson.hpp>

using namespace geode::prelude;

struct Settings {
  bool enabled = true;

  int defaultTime = 1000;
  bool enableDefault = false;
};
static Settings settings;

struct RespawnTime {
  std::string id;

  bool nEnabled = settings.enableDefault;
  bool pEnabled = settings.enableDefault;

  int normal = settings.defaultTime;
  int practice = settings.defaultTime;
};

std::string getLevelKey(GJGameLevel* level) {
  if (!level) return "";

  int id = (level->m_levelID > 0) ? level->m_levelID.value() : EditorIDs::getID(level);
  std::string key = std::to_string(id);

  if (level->m_levelType == GJLevelType::Main) key += "-local";
  if (level->m_levelType == GJLevelType::Editor) key += "-editor";
  if (level->m_dailyID > 0) key += "-daily";
  if (level->m_gauntletLevel) key += "-gauntlet";

  return key;
}

template<>
struct matjson::Serialize<RespawnTime> {
  static Result<RespawnTime> fromJson(matjson::Value const& val) {
    GEODE_UNWRAP_INTO(std::string id, val["id"].asString());

    GEODE_UNWRAP_INTO(bool nEnabled, val["nEnabled"].asBool());
    GEODE_UNWRAP_INTO(bool pEnabled, val["pEnabled"].asBool());

    GEODE_UNWRAP_INTO(int normal, val["normal"].asInt());
    GEODE_UNWRAP_INTO(int practice, val["practice"].asInt());
    
    return Ok(RespawnTime{ id, nEnabled, pEnabled, normal, practice });
  }

  static matjson::Value toJson(RespawnTime const& val) {
    auto obj = matjson::Value();
    obj["id"] = val.id;

    obj["nEnabled"] = val.nEnabled;
    obj["pEnabled"] = val.pEnabled;

    obj["normal"] = val.normal;
    obj["practice"] = val.practice;

    return obj;
  }
};

RespawnTime getRespawnTime(GJGameLevel* level) {
  return Mod::get()->getSavedValue<RespawnTime>(
    getLevelKey(level), RespawnTime{ getLevelKey(level) }
  );
}

class RespawnPopup : public geode::Popup {
protected:
  GJGameLevel* m_level;

  std::string m_key;
  RespawnTime m_respawnTime;

  TextInput* m_input1;
  CCMenuItemToggler* m_checkbox1;

  TextInput* m_input2;
  CCMenuItemToggler* m_checkbox2;

  bool setup(RespawnPopup* popup, GJGameLevel* level) {
    this->setKeyboardEnabled(true);
    this->setTitle("Respawn Time");

    popup->m_noElasticity = true;
    m_level = level;

    m_key = getLevelKey(m_level);
    m_respawnTime = getRespawnTime(m_level);

    auto winSize = popup->getContentSize();
    auto menu = CCMenu::create();

    menu->setPosition({ 0.5, 0.5 });
    menu->setID("checkbox-menu");

    float xoff1 = 55.f, xoff2 = 20.f;
    float yoff1 = -10.f, yoff2 = 30.f;

    m_checkbox1 = createBox(winSize, m_respawnTime.nEnabled, xoff1, yoff1, 0);
    m_checkbox2 = createBox(winSize, m_respawnTime.pEnabled, xoff1, yoff2, 1);

    menu->addChild(m_checkbox1);
    menu->addChild(m_checkbox2);

    popup->addChild(menu);

    m_input1 = createInput(winSize, m_respawnTime.normal, xoff2, yoff1, "Normal");
    m_input2 = createInput(winSize, m_respawnTime.practice, xoff2, yoff2, "Practice");

    popup->addChild(m_input1);
    popup->addChild(m_input2);

    return true;
  }

  TextInput* createInput(CCSize winSize, int val, float xoff, float yoff, std::string placeholder) {
    auto input = TextInput::create(100.f, fmt::format("{} (ms)", placeholder).c_str());
    input->setString(std::to_string(val));

    input->setAnchorPoint({ 0.5f, 0.5f });
    input->setPosition(CCPoint{ winSize.width / 2 + xoff, winSize.height / 2 - yoff });

    input->setFilter("0123456789");
    input->setMaxCharCount(5);

    return input;
  }

  CCMenuItemToggler* createBox(CCSize winSize, bool val, float xoff, float yoff, int i) {
    auto checkbox = CCMenuItemToggler::create(
      CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png"), CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png"),
      this, i == 0 ? menu_selector(RespawnPopup::onToggle1) : menu_selector(RespawnPopup::onToggle2)
    );
    checkbox->toggle(val);

    checkbox->setAnchorPoint({ 0.5f, 0.5f });
    checkbox->setPosition(CCPoint{ winSize.width / 2 - xoff, winSize.height / 2 - yoff });

    return checkbox;
  }

  void onToggle1(CCObject* sender) {
    m_respawnTime.nEnabled = !m_checkbox1->isToggled();

    if (m_level) Mod::get()->setSavedValue(
      m_key, RespawnTime{ 
        m_respawnTime.id, m_respawnTime.nEnabled, m_respawnTime.pEnabled, 
        m_respawnTime.normal, m_respawnTime.practice
      }
    );
  }

  void onToggle2(CCObject* sender) {
    m_respawnTime.pEnabled = !m_checkbox2->isToggled();

    if (m_level) Mod::get()->setSavedValue(
      m_key, RespawnTime{ 
        m_respawnTime.id, m_respawnTime.nEnabled, m_respawnTime.pEnabled, 
        m_respawnTime.normal, m_respawnTime.practice
      }
    );
  }

  void onClose(CCObject* sender) override {
    Popup::onClose(sender);
    log::info("{}, {}", m_respawnTime.nEnabled, m_respawnTime.pEnabled);

    int normal = utils::numFromString<int>(m_input1->getString()).unwrapOr(settings.defaultTime);
    int practice = utils::numFromString<int>(m_input2->getString()).unwrapOr(settings.defaultTime);

    m_respawnTime.normal = std::clamp(normal, 0, 10000);
    m_respawnTime.practice = std::clamp(practice, 0, 10000);

    if (m_level) {
      Mod::get()->setSavedValue(
        m_key, RespawnTime{ 
          m_respawnTime.id, m_respawnTime.nEnabled, m_respawnTime.pEnabled, 
          m_respawnTime.normal, m_respawnTime.practice
        }
      );
    }
  }
  
public:
  static RespawnPopup* create(GJGameLevel* level) {
    auto ret = new RespawnPopup();

    if (ret->init(170.f, 120.f)) {
      ret->setup(ret, level);
      ret->autorelease();

      return ret;
    }

    delete ret;
    return nullptr;
  }
};

class $modify(MyPlayLayer, PlayLayer) {
  struct Fields {
    bool m_respawn = false;
  };

  void destroyPlayer(PlayerObject* plr, GameObject* obj) {
    PlayLayer::destroyPlayer(plr, obj);
    if (!settings.enabled) return;

    auto respawnTime = getRespawnTime(m_level);
    float time = (m_isPracticeMode && respawnTime.pEnabled ? respawnTime.practice : respawnTime.normal) / 1000.f;

    if ((respawnTime.nEnabled || respawnTime.pEnabled) && !m_fields->m_respawn && plr->m_isDead && !m_hasCompletedLevel) {
      m_fields->m_respawn = true;

      auto delay = CCDelayTime::create(time);
      auto callback = cocos::CallFuncExt::create([this]() {
        m_fields->m_respawn = false;
        this->delayedResetLevel();
      });

      auto sequence = CCSequence::create(delay, callback, nullptr);
      this->runAction(sequence);
    }
  }

  void resetLevel() {
    if (!m_fields->m_respawn) PlayLayer::resetLevel();
  }
};

class $modify(MyPauseLayer, PauseLayer) {
  struct Fields {
    CCNode* m_menu;
  };

  void customSetup() {
    PauseLayer::customSetup();
    if (!settings.enabled) return;

    m_fields->m_menu = this->m_mainLayer->getChildByID("left-button-menu");
    if (!m_fields->m_menu) return;

    this->setupButton();
  }

  void setupButton() {
    if (!settings.enabled || !m_fields->m_menu) return;

    auto bgSpr = CCSprite::createWithSpriteFrameName("GJ_plainBtn_001.png");
    auto btnSpr = CCSprite::create("respawn_btn.png"_spr);
    if (!bgSpr || !btnSpr) return;

    btnSpr->setScale(0.25f);
    btnSpr->setPosition(bgSpr->getContentSize() / 2);

    bgSpr->addChild(btnSpr);
    bgSpr->setScale(0.575f);

    auto btn = CCMenuItemSpriteExtra::create(
      bgSpr, nullptr, this, menu_selector(MyPauseLayer::openPopup)
    );
    if (!btn) return;

    btn->setID("respawn-options-btn");
    btn->setZOrder(-1);

    m_fields->m_menu->addChild(btn);
    m_fields->m_menu->updateLayout();
  }

  void openPopup(CCObject* sender) {
    RespawnPopup::create(PlayLayer::get()->m_level)->show();
  }
};

$on_mod(Loaded) {
  settings.enabled = Mod::get()->getSettingValue<bool>("enabled");

  settings.defaultTime = Mod::get()->getSettingValue<int>("default-time");
  settings.enableDefault = Mod::get()->getSettingValue<bool>("enable-default");

  listenForSettingChanges<bool>("enabled", [](bool value) {
    settings.enabled = value;
  });

  listenForSettingChanges<int>("default-time", [](int value) {
    settings.defaultTime = value;
  });
  listenForSettingChanges<bool>("enable-default", [](bool value) {
    settings.enableDefault = value;
  });
};