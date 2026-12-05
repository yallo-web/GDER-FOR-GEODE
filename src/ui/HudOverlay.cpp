#ifdef GDER_GEODE_BUILD
#include "gder/UI.hpp"

using namespace geode::prelude;

namespace gder::ui {

HudOverlayNode* HudOverlayNode::create() {
    auto ret = new HudOverlayNode();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool HudOverlayNode::init() {
    if (!CCNode::init()) return false;

    const auto winSize = CCDirector::get()->getWinSize();

    m_fpsLabel = CCLabelBMFont::create("FPS: --", "chatFont.fnt");
    m_fpsLabel->setScale(0.55f);
    m_fpsLabel->setAnchorPoint({0.f, 1.f});
    m_fpsLabel->setPosition({8.f, winSize.height - 6.f});
    this->addChild(m_fpsLabel);

    m_netLabel = CCLabelBMFont::create("", "chatFont.fnt");
    m_netLabel->setScale(0.5f);
    m_netLabel->setAnchorPoint({0.f, 1.f});
    m_netLabel->setPosition({8.f, winSize.height - 18.f});
    this->addChild(m_netLabel);

    m_ramLabel = CCLabelBMFont::create("", "chatFont.fnt");
    m_ramLabel->setScale(0.5f);
    m_ramLabel->setAnchorPoint({0.f, 1.f});
    m_ramLabel->setPosition({8.f, winSize.height - 30.f});
    this->addChild(m_ramLabel);

    m_autosaveToast = CCLabelBMFont::create("", "goldFont.fnt");
    m_autosaveToast->setScale(0.45f);
    m_autosaveToast->setPosition({winSize.width - 95.f, winSize.height - 16.f});
    m_autosaveToast->setOpacity(0);
    this->addChild(m_autosaveToast);

    this->scheduleUpdate();
    return true;
}

void HudOverlayNode::update(float dt) {
    auto& perf = core::GderEngine::instance().perf();
    perf.recordFrameDelta(dt);

    bool showFps = true;
    bool showNet = false;
    bool showRam = false;
    core::GderEngine::instance().withActiveProfile([&](const GderProfile& p) {
        showFps = p.gameplay.showFpsCounter;
        showNet = p.gameplay.showNetworkStats;
        showRam = p.gameplay.showRamStats;
    });

    if (showRam) perf.sampleProcessMemory();
    auto snap = perf.snapshot();

    if (m_fpsLabel) {
        m_fpsLabel->setVisible(showFps);
        if (showFps) {
            m_fpsLabel->setString(("FPS: " + std::to_string(static_cast<int>(snap.fps + 0.5f))).c_str());
        }
    }
    if (m_netLabel) {
        m_netLabel->setVisible(showNet);
        if (showNet) {
            m_netLabel->setString(("LAN TX:" + std::to_string(snap.netBytesSent / 1024) + "KB RX:" +
                std::to_string(snap.netBytesRecv / 1024) + "KB").c_str());
        }
    }
    if (m_ramLabel) {
        m_ramLabel->setVisible(showRam);
        if (showRam) {
            m_ramLabel->setString(("RAM: " + std::to_string(snap.ramUsageKb / 1024) + " MB").c_str());
        }
    }
}

void HudOverlayNode::showAutosaveToast(std::string_view text) {
    if (!m_autosaveToast) return;
    m_autosaveToast->setString(std::string(text).c_str());
    m_autosaveToast->stopAllActions();
    m_autosaveToast->setOpacity(255);
    m_autosaveToast->runAction(CCSequence::create(
        CCDelayTime::create(1.5f),
        CCFadeOut::create(0.4f),
        nullptr
    ));
}

} // namespace gder::ui
#endif // GDER_GEODE_BUILD
