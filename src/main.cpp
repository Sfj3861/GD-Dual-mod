#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

// The previous CCRenderTexture duplication and global CCTouch remapping
// were removed: they duplicated one scene and distorted menu touch input.
// They did not create two independently playable levels.

class GDDualLevelLoader : public CCNode, public LevelDownloadDelegate {
public:
    static GDDualLevelLoader* create(int levelID) {
        auto ret = new GDDualLevelLoader();
        if (ret->init(levelID)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    ~GDDualLevelLoader() override {
        restoreDelegate();
        if (m_loadedLevel) m_loadedLevel->release();
    }

    void levelDownloadFinished(GJGameLevel* level) override {
        restoreDelegate();
        if (!level) {
            log::error("GD Dual: alternate level download returned no level.");
            return;
        }
        if (m_loadedLevel) m_loadedLevel->release();
        m_loadedLevel = level;
        m_loadedLevel->retain();
        log::info("GD Dual: alternate level {} downloaded successfully ({}).",
            m_requestedLevelID, level->m_levelName);
    }

    void levelDownloadFailed(int response) override {
        restoreDelegate();
        log::error("GD Dual: could not download alternate level {} (response {}).",
            m_requestedLevelID, response);
    }

private:
    int m_requestedLevelID = 0;
    LevelDownloadDelegate* m_previousDelegate = nullptr;
    GJGameLevel* m_loadedLevel = nullptr;

    void restoreDelegate() {
        auto manager = GameLevelManager::sharedState();
        if (manager && manager->m_levelDownloadDelegate == this)
            manager->m_levelDownloadDelegate = m_previousDelegate;
    }

    bool init(int levelID) {
        if (!CCNode::init() || levelID <= 0) return false;
        m_requestedLevelID = levelID;
        auto manager = GameLevelManager::sharedState();
        if (!manager) return false;
        m_previousDelegate = manager->m_levelDownloadDelegate;
        manager->m_levelDownloadDelegate = this;
        manager->downloadLevel(levelID, false, 0);
        log::info("GD Dual: requesting alternate level {}.", levelID);
        return true;
    }
};

class $modify(GDDualPlayLayer, PlayLayer) {
    struct Fields {
        GDDualLevelLoader* levelLoader = nullptr;
        bool alternateRequested = false;
    };

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        auto mod = Mod::get();
        if (!mod || !mod->getSettingValue<bool>("activate") || !m_level) return;
        if (m_fields->alternateRequested) return;

        for (int i = 1; i <= 30; ++i) {
            auto suffix = fmt::format("{:02}", i);
            auto sourceKey = fmt::format("origen_{}", suffix);
            auto alternateKey = fmt::format("alternativa_{}", suffix);
            const int sourceID = mod->getSettingValue<int>(sourceKey);
            const int alternateID = mod->getSettingValue<int>(alternateKey);
            if (sourceID > 0 && alternateID > 0 && m_level->m_levelID == sourceID) {
                m_fields->alternateRequested = true;
                m_fields->levelLoader = GDDualLevelLoader::create(alternateID);
                if (m_fields->levelLoader) {
                    this->getParent()->addChild(m_fields->levelLoader);
                    log::info("GD Dual: pair {} matched ({} -> {}); alternate download requested.",
                        i, sourceID, alternateID);
                }
                break;
            }
        }
    }
};
