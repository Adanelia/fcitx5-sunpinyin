/*
 * SPDX-FileCopyrightText: 2010~2017 CSSlayer <wengxt@gmail.com>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef _FCITX5_SUNPINYIN_EIM_H_
#define _FCITX5_SUNPINYIN_EIM_H_

#include <cstddef>
#include <fcitx-config/configuration.h>
#include <fcitx-config/enum.h>
#include <fcitx-config/iniparser.h>
#include <fcitx-config/option.h>
#include <fcitx-config/rawconfig.h>
#include <fcitx-utils/i18n.h>
#include <fcitx-utils/trackableobject.h>
#include <fcitx/addonfactory.h>
#include <fcitx/addoninstance.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/instance.h>
#include <memory>
#include <string>
#include <sunpinyin.h>

namespace fcitx {

enum class SunpinyinShuangpinScheme {
    MS2003,
    ABC,
    ZIRANMA,
    PINYINJIAJIA,
    ZIGUANG,
    XIAOHE,
};

FCITX_CONFIG_ENUM_NAME_WITH_I18N(SunpinyinShuangpinScheme, N_("MS2003"),
                                 N_("ABC"), N_("ZIRANMA"), N_("PINYINJIAJIA"),
                                 N_("ZIGUANG"), N_("XIAOHE"));

FCITX_CONFIGURATION(
    SunpinyinConfig,
    Option<bool> useShuangpin{this, "UseShuangpin",
                              _("Use Shuangpin Instead of Quanpin"), false};
    OptionWithAnnotation<SunpinyinShuangpinScheme,
                         SunpinyinShuangpinSchemeI18NAnnotation>
        shuangpinScheme{this, "ShuangpinScheme",
                        _("Shuangpin Scheme in Sunpinyin"),
                        SunpinyinShuangpinScheme::MS2003};
    Option<bool> fuzzySegmentation{this, "FuzzySegmentation",
                                   _("Fuzzy Segmentation"), true};
    Option<bool> fuzzyInnerSegmentation{this, "FuzzyInnerSegmentation",
                                        _("Fuzzy Inner Segmentation"), false};
    Option<bool> enableSimplerInitials{
        this, "EnableSimplerInitials",
        _("Simpler Initials (z/c/s -> zh/ch/sh)"), true};
    Option<int, IntConstrain> maxBest{
        this, "MaxBest", _("Number of sentence that sunpinyin guess"), 1,
        IntConstrain(1, 3)};
    Option<int, IntConstrain> maxTail{this, "MaxTail",
                                      _("Number of Best Tail Candidate"), 0,
                                      IntConstrain(0, 2)};
    Option<int, IntConstrain> memoryStrength{
        this, "MemoryStrength", _("Memory Strength"), 3, IntConstrain(0, 10)};
    Option<bool> processPunc{this, "ProcessPunc",
                             _("Let sunpinyin process punctuation"), false};
    Option<bool> fuzzyZhiZi{this, "FuzzyZhiZi", _("Fuzzy Zhi Zi"), false};
    Option<bool> fuzzyChiCi{this, "FuzzyChiCi", _("Fuzzy Chi Ci"), false};
    Option<bool> fuzzyShiSi{this, "FuzzyShiSi", _("Fuzzy Shi Si"), false};
    Option<bool> fuzzyAnAng{this, "FuzzyAnAng", _("Fuzzy An Ang"), false};
    Option<bool> fuzzyOnOng{this, "FuzzyOnOng", _("Fuzzy On Ong"), false};
    Option<bool> fuzzyEnEng{this, "FuzzyEnEng", _("Fuzzy En Eng"), false};
    Option<bool> fuzzyInIng{this, "FuzzyInIng", _("Fuzzy In Ing"), false};
    Option<bool> fuzzyEngOng{this, "FuzzyEngOng", _("Fuzzy Eng Ong"), false};
    Option<bool> fuzzyIanIang{this, "FuzzyIanIang", _("Fuzzy Ian Iang"), false};
    Option<bool> fuzzyUanUang{this, "FuzzyUanUang", _("Fuzzy Uan Uang"), false};
    Option<bool> fuzzyNeLe{this, "FuzzyNeLe", _("Fuzzy Ne Le"), false};
    Option<bool> fuzzyFoHe{this, "FuzzyFoHe", _("Fuzzy Fo He"), false};
    Option<bool> fuzzyLeRi{this, "FuzzyLeRi", _("Fuzzy Le Ri"), false};
    Option<bool> fuzzyKeGe{this, "FuzzyKeGe", _("Fuzzy Ke Ge"), false};
    Option<bool> autoCorrectingGnNg{this, "AutoCorrectinggnng",
                                    _("AutoCorrect gn ng"), true};
    Option<bool> autoCorrectingUenUn{this, "AutoCorrectingUenUn",
                                     _("AutoCorrect Uen Un"), false};
    Option<bool> autoCorrectingImgIng{this, "AutoCorrectingImgIng",
                                      _("AutoCorrect Img Ing"), false};
    Option<bool> autoCorrectingIouIu{this, "AutoCorrectingIouIu",
                                     _("AutoCorrect Iou Iu"), false};
    Option<bool> autoCorrectingUeiUi{this, "AutoCorrectingUeiUi",
                                     _("AutoCorrect Uei Ui"), false};);

class SunpinyinEngine;

class SunpinyinWinHandler final : public CIMIWinHandler {
public:
    explicit SunpinyinWinHandler(SunpinyinEngine *engine) : engine_(engine) {}

    void commit(const TWCHAR *str) override;
    void updatePreedit(const IPreeditString *ppd) override;
    void updateCandidates(const ICandidateList *pcl) override;
    void updateStatus(int key, int value) override;

private:
    SunpinyinEngine *engine_;
};

class SunpinyinEngine final : public InputMethodEngine {
public:
    SunpinyinEngine(Instance *instance);
    ~SunpinyinEngine() override;

    void activate(const InputMethodEntry &entry,
                  InputContextEvent &event) override;
    void deactivate(const InputMethodEntry &entry,
                    InputContextEvent &event) override;
    void keyEvent(const InputMethodEntry &entry, KeyEvent &keyEvent) override;
    void reset(const InputMethodEntry &entry,
               InputContextEvent &event) override;
    void save() override;
    void reloadConfig() override;

    const Configuration *getConfig() const override { return &config_; }
    void setConfig(const RawConfig &config) override;

    const SunpinyinConfig &config() const { return config_; }

    void updateUI(InputContext *ic);
    void updatePreedit(InputContext *ic);
    void selectCandidate(int index, InputContext *ic);
    void setCommitText(const TWCHAR *text);

private:
    bool ensureView();
    void destroyView();
    void applyConfig();
    void applyGlobalConfig();
    void applyViewConfig();
    void syncPunctuation();

    bool handleCandidateKeyEvent(KeyEvent &keyEvent);
    bool handlePunctuation(InputContext *ic, uint32_t unicode);
    bool sendKeyToView(InputContext *ic, const CKeyEvent &key);
    void flushCommit(InputContext *ic);
    std::string preeditText() const;
    static std::string preeditText(const CPreEditString &ppd);
    static void commitWithCursor(InputContext *ic, const std::string &text,
                                 size_t cursor);

    FCITX_ADDON_DEPENDENCY_LOADER(punctuation, instance_->addonManager());

    Instance *instance_;
    SunpinyinConfig config_;
    SunpinyinWinHandler handler_{this};
    CIMIClassicView *view_ = nullptr;
    bool viewShuangpin_ = false;
    std::string pendingCommit_;
    TrackableObjectReference<InputContext> ic_;
};

class SunpinyinEngineFactory : public AddonFactory {
public:
    AddonInstance *create(AddonManager *manager) override {
        registerDomain("fcitx5-sunpinyin", FCITX_INSTALL_LOCALEDIR);
        return new SunpinyinEngine(manager->instance());
    }
};

} // namespace fcitx

#endif // _FCITX5_SUNPINYIN_EIM_H_
