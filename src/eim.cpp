/*
 * SPDX-FileCopyrightText: 2010~2017 CSSlayer <wengxt@gmail.com>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "eim.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fcitx-utils/capabilityflags.h>
#include <fcitx-utils/key.h>
#include <fcitx-utils/keysym.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/textformatflags.h>
#include <fcitx-utils/utf8.h>
#include <fcitx/candidatelist.h>
#include <fcitx/event.h>
#include <fcitx/inputpanel.h>
#include <fcitx/text.h>
#include <fcitx/userinterface.h>
#include <punctuation_public.h>
#include <string_view>
#include <utility>

FCITX_DEFINE_LOG_CATEGORY(sunpinyin_log, "sunpinyin");
#define SUNPINYIN_DEBUG() FCITX_LOGC(sunpinyin_log, Debug)

namespace fcitx {

namespace {

constexpr unsigned kCandiWindowSize = 2048;
constexpr auto kPunctuation =
    std::string_view("!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~");

const KeyList &selectionKeys() {
    static const KeyList keys = {
        Key(FcitxKey_1), Key(FcitxKey_2), Key(FcitxKey_3), Key(FcitxKey_4),
        Key(FcitxKey_5), Key(FcitxKey_6), Key(FcitxKey_7), Key(FcitxKey_8),
        Key(FcitxKey_9), Key(FcitxKey_0)};
    return keys;
}

std::string twcharToUTF8(const TWCHAR *str, size_t size) {
    std::string result;
    if (!str) {
        return result;
    }
    for (size_t i = 0; i < size; ++i) {
        if (utf8::UCS4IsValid(str[i])) {
            result.append(utf8::UCS4ToUTF8(str[i]));
        }
    }
    return result;
}

std::string twcharToUTF8(const TWCHAR *str) {
    size_t size = 0;
    if (str) {
        while (str[size]) {
            ++size;
        }
    }
    return twcharToUTF8(str, size);
}

unsigned sunpinyinModifiers(const Key &key) {
    unsigned modifiers = 0;
    const auto states = key.states();
    if (states.test(KeyState::Shift)) {
        modifiers |= IM_SHIFT_MASK;
    }
    if (states.test(KeyState::Ctrl)) {
        modifiers |= IM_CTRL_MASK;
    }
    if (states.test(KeyState::Alt)) {
        modifiers |= IM_ALT_MASK;
    }
    if (states.test(KeyState::Super)) {
        modifiers |= IM_SUPER_MASK;
    }
    return modifiers;
}

int digitFromKey(const Key &key) {
    const auto sym = key.sym();
    if (sym >= FcitxKey_0 && sym <= FcitxKey_9) {
        return sym - FcitxKey_0;
    }
    if (sym >= FcitxKey_KP_0 && sym <= FcitxKey_KP_9) {
        return sym - FcitxKey_KP_0;
    }
    return -1;
}

bool isEditingKey(const Key &key) {
    return key.check(FcitxKey_BackSpace) || key.check(FcitxKey_Delete) ||
           key.check(FcitxKey_Escape) || key.check(FcitxKey_Left) ||
           key.check(FcitxKey_Right) || key.check(FcitxKey_Home) ||
           key.check(FcitxKey_End);
}

class SunpinyinCandidateWord final : public CandidateWord {
public:
    SunpinyinCandidateWord(SunpinyinEngine *engine, std::string text, int index)
        : CandidateWord(Text(std::move(text))), engine_(engine), index_(index) {
    }

    void select(InputContext *inputContext) const override {
        engine_->selectCandidate(index_, inputContext);
    }

    int index() const { return index_; }

private:
    SunpinyinEngine *engine_;
    int index_;
};

} // namespace

SunpinyinEngine::SunpinyinEngine(Instance *instance) : instance_(instance) {
    reloadConfig();
}

SunpinyinEngine::~SunpinyinEngine() { destroyView(); }

void SunpinyinEngine::reloadConfig() {
    readAsIni(config_, "conf/sunpinyin.conf");
    applyConfig();
}

void SunpinyinEngine::setConfig(const RawConfig &config) {
    config_.load(config, true);
    applyConfig();
    safeSaveAsIni(config_, "conf/sunpinyin.conf");
}

void SunpinyinEngine::applyConfig() {
    applyGlobalConfig();

    if (view_ && viewShuangpin_ != *config_.useShuangpin) {
        destroyView();
    }

    if (view_) {
        applyViewConfig();
        syncPunctuation();
        if (auto *ic = ic_.get()) {
            updateUI(ic);
        }
    }
}

void SunpinyinEngine::applyGlobalConfig() {
    string_pairs fuzzy;
    auto addFuzzy = [&fuzzy](bool enabled, const char *first,
                             const char *second) {
        if (enabled) {
            fuzzy.emplace_back(first, second);
        }
    };
    addFuzzy(*config_.fuzzyShiSi, "sh", "s");
    addFuzzy(*config_.fuzzyZhiZi, "zh", "z");
    addFuzzy(*config_.fuzzyChiCi, "ch", "c");
    addFuzzy(*config_.fuzzyAnAng, "an", "ang");
    addFuzzy(*config_.fuzzyOnOng, "on", "ong");
    addFuzzy(*config_.fuzzyEnEng, "en", "eng");
    addFuzzy(*config_.fuzzyInIng, "in", "ing");
    addFuzzy(*config_.fuzzyEngOng, "eng", "ong");
    addFuzzy(*config_.fuzzyIanIang, "ian", "iang");
    addFuzzy(*config_.fuzzyUanUang, "uan", "uang");
    addFuzzy(*config_.fuzzyNeLe, "n", "l");
    addFuzzy(*config_.fuzzyFoHe, "f", "h");
    addFuzzy(*config_.fuzzyLeRi, "l", "r");
    addFuzzy(*config_.fuzzyKeGe, "k", "g");

    auto &quanpin = AQuanpinSchemePolicy::instance();
    auto &shuangpin = AShuangpinSchemePolicy::instance();

    const bool fuzzyEnabled = !fuzzy.empty();
    const bool simplerEnabled = *config_.enableSimplerInitials;

    quanpin.clearFuzzyPinyinPairs();
    shuangpin.clearFuzzyPinyinPairs();

    quanpin.setFuzzyForwarding(fuzzyEnabled, simplerEnabled);
    shuangpin.setFuzzyForwarding(fuzzyEnabled, simplerEnabled);

    if (simplerEnabled) {
        const string_pairs simpler{{"z", "zh"}, {"c", "ch"}, {"s", "sh"}};
        quanpin.setFuzzyPinyinPairs(simpler, false);
        shuangpin.setFuzzyPinyinPairs(simpler, false);
    }
    if (fuzzyEnabled) {
        quanpin.setFuzzyPinyinPairs(fuzzy);
        shuangpin.setFuzzyPinyinPairs(fuzzy);
    }

    string_pairs correction;
    auto addCorrection = [&correction](bool enabled, const char *first,
                                       const char *second) {
        if (enabled) {
            correction.emplace_back(first, second);
        }
    };
    addCorrection(*config_.autoCorrectingUenUn, "uen", "un");
    addCorrection(*config_.autoCorrectingImgIng, "img", "ing");
    addCorrection(*config_.autoCorrectingIouIu, "iou", "iu");
    addCorrection(*config_.autoCorrectingUeiUi, "uei", "ui");
    addCorrection(*config_.autoCorrectingGnNg, "ign", "ing");
    addCorrection(*config_.autoCorrectingGnNg, "ogn", "ong");
    addCorrection(*config_.autoCorrectingGnNg, "agn", "ang");
    addCorrection(*config_.autoCorrectingGnNg, "egn", "eng");

    if (!correction.empty()) {
        quanpin.setAutoCorrecting(true);
        quanpin.setAutoCorrectionPairs(correction);
    } else {
        quanpin.setAutoCorrecting(false);
    }

    shuangpin.setShuangpinType(static_cast<EShuangpinType>(
        static_cast<int>(*config_.shuangpinScheme)));
    quanpin.setFuzzySegmentation(*config_.fuzzySegmentation);
    quanpin.setInnerFuzzySegmentation(*config_.fuzzyInnerSegmentation);
}

void SunpinyinEngine::applyViewConfig() {
    if (!view_) {
        return;
    }

    view_->setCandiWindowSize(kCandiWindowSize);
    if (auto *profile = view_->getHotkeyProfile()) {
        profile->clear();
    }
    view_->setCancelOnBackspace(true);
    if (auto *context = view_->getIC()) {
        context->setHistoryPower(*config_.memoryStrength);
        context->setMaxBest(static_cast<size_t>(*config_.maxBest + 1));
        context->setMaxTailCandidateNum(static_cast<size_t>(*config_.maxTail));
    }
    view_->setStatusAttrValue(CIMIWinHandler::STATUS_ID_CN, 1);
    view_->setStatusAttrValue(CIMIWinHandler::STATUS_ID_FULLSYMBOL, 0);
    view_->setStatusAttrValue(CIMIWinHandler::STATUS_ID_FULLPUNC,
                              *config_.processPunc || !punctuation());
}

void SunpinyinEngine::syncPunctuation() {
    if (!view_) {
        return;
    }

    auto *punc = punctuation();
    view_->setStatusAttrValue(CIMIWinHandler::STATUS_ID_FULLPUNC,
                              *config_.processPunc || !punc);
    if (!punc) {
        return;
    }

    string_pairs mapping;
    for (const char ch : kPunctuation) {
        const auto candidates =
            punc->call<IPunctuation::getPunctuationCandidates>(
                "zh_CN", static_cast<uint32_t>(ch));
        for (const auto &candidate : candidates) {
            if (!candidate.empty()) {
                mapping.emplace_back(std::string(1, ch), candidate);
            }
        }
    }
    if (!mapping.empty()) {
        ASimplifiedChinesePolicy::instance().setPunctMapping(mapping);
    }
}

bool SunpinyinEngine::ensureView() {
    const bool shuangpin = *config_.useShuangpin;
    if (view_ && viewShuangpin_ == shuangpin) {
        return true;
    }

    destroyView();

    auto &factory = CSunpinyinSessionFactory::getFactory();
    factory.setLanguage(CSunpinyinSessionFactory::SIMPLIFIED_CHINESE);
    factory.setInputStyle(CSunpinyinSessionFactory::CLASSIC_STYLE);
    factory.setPinyinScheme(shuangpin ? CSunpinyinSessionFactory::SHUANGPIN
                                      : CSunpinyinSessionFactory::QUANPIN);
    factory.setCandiWindowSize(kCandiWindowSize);
    view_ = static_cast<CIMIClassicView *>(factory.createSession());
    viewShuangpin_ = shuangpin;

    if (!view_) {
        FCITX_LOG(Error) << "Failed to create sunpinyin session. Check that "
                            "the sunpinyin data files are installed.";
        return false;
    }

    view_->attachWinHandler(&handler_);
    view_->getIC()->setCharsetLevel(3);
    applyViewConfig();
    syncPunctuation();
    return true;
}

void SunpinyinEngine::destroyView() {
    if (!view_) {
        return;
    }

    auto &factory = CSunpinyinSessionFactory::getFactory();
    factory.setLanguage(CSunpinyinSessionFactory::SIMPLIFIED_CHINESE);
    factory.setInputStyle(CSunpinyinSessionFactory::CLASSIC_STYLE);
    factory.setPinyinScheme(viewShuangpin_ ? CSunpinyinSessionFactory::SHUANGPIN
                                           : CSunpinyinSessionFactory::QUANPIN);
    factory.destroySession(view_);
    view_ = nullptr;
    pendingCommit_.clear();
}

void SunpinyinEngine::activate(const InputMethodEntry & /*entry*/,
                               InputContextEvent &event) {
    auto *ic = event.inputContext();
    if (!ic_.isNull() && ic_.get() != ic) {
        if (view_) {
            view_->clearIC();
        }
        if (auto *oldIc = ic_.get()) {
            updateUI(oldIc);
        }
    }
    ic_ = ic->watch();
    if (ensureView()) {
        updateUI(ic);
    }
}

void SunpinyinEngine::deactivate(const InputMethodEntry &entry,
                                 InputContextEvent &event) {
    reset(entry, event);
}

void SunpinyinEngine::reset(const InputMethodEntry & /*entry*/,
                            InputContextEvent &event) {
    pendingCommit_.clear();
    if (view_) {
        view_->clearIC();
    }
    if (auto *ic = event.inputContext()) {
        updateUI(ic);
    }
}

void SunpinyinEngine::save() {
    if (view_ && view_->getIC()) {
        view_->getIC()->memorize();
    }
}

void SunpinyinEngine::setCommitText(const TWCHAR *text) {
    pendingCommit_.append(twcharToUTF8(text));
}

void SunpinyinEngine::flushCommit(InputContext *ic) {
    if (!ic || pendingCommit_.empty()) {
        return;
    }
    ic->commitString(pendingCommit_);
    pendingCommit_.clear();
}

std::string SunpinyinEngine::preeditText() const {
    if (!view_) {
        return {};
    }
    CPreEditString ppd;
    view_->getPreeditString(ppd);
    return preeditText(ppd);
}

std::string SunpinyinEngine::preeditText(const CPreEditString &ppd) {
    return twcharToUTF8(ppd.string(), static_cast<size_t>(ppd.size()));
}

void SunpinyinEngine::commitWithCursor(InputContext *ic,
                                       const std::string &text, size_t cursor) {
    if (text.empty()) {
        return;
    }

    const size_t length = utf8::lengthValidated(text);
    if (length == utf8::INVALID_LENGTH) {
        ic->commitString(text);
        return;
    }
    cursor = std::min(cursor, length);

    if (ic->capabilityFlags().test(CapabilityFlag::CommitStringWithCursor)) {
        ic->commitStringWithCursor(text, cursor);
        return;
    }

    ic->commitString(text);
    for (size_t i = cursor; i < length; ++i) {
        ic->forwardKey(Key(FcitxKey_Left));
    }
}

void SunpinyinEngine::updatePreedit(InputContext *ic) {
    ic->inputPanel().setClientPreedit(Text());
    ic->inputPanel().setPreedit(Text());

    if (!view_) {
        ic->updatePreedit();
        return;
    }

    CPreEditString ppd;
    view_->getPreeditString(ppd);
    if (ppd.size() == 0) {
        ic->updatePreedit();
        return;
    }

    std::string text;
    size_t cursor = 0;
    for (int i = 0; i < ppd.size(); ++i) {
        if (i == ppd.caret()) {
            cursor = text.size();
        }
        const auto ch = ppd.string()[i];
        if (utf8::UCS4IsValid(ch)) {
            text.append(utf8::UCS4ToUTF8(ch));
        }
    }
    if (ppd.caret() >= ppd.size()) {
        cursor = text.size();
    }

    Text preedit;
    preedit.setCursor(cursor);
    preedit.append(text, TextFormatFlag::Underline);

    if (ic->capabilityFlags().test(CapabilityFlag::Preedit)) {
        ic->inputPanel().setClientPreedit(preedit);
    } else {
        ic->inputPanel().setPreedit(preedit);
    }
    ic->updatePreedit();
}

void SunpinyinEngine::updateUI(InputContext *ic) {
    if (!ic) {
        return;
    }

    ic->inputPanel().reset();
    updatePreedit(ic);

    if (view_) {
        CCandidateList candidates;
        view_->getCandidateList(candidates, 0, kCandiWindowSize);
        if (candidates.size() > 0) {
            auto list = std::make_unique<CommonCandidateList>();
            list->setPageSize(
                std::max(1, instance_->globalConfig().defaultPageSize()));
            list->setSelectionKey(selectionKeys());
            list->setLayoutHint(CandidateLayoutHint::Horizontal);
            for (int i = 0; i < candidates.size(); ++i) {
                list->append<SunpinyinCandidateWord>(
                    this, twcharToUTF8(candidates.candiString(i)), i);
            }
            ic->inputPanel().setCandidateList(std::move(list));
        }
    }

    ic->updateUserInterface(UserInterfaceComponent::InputPanel);
}

void SunpinyinEngine::selectCandidate(int index, InputContext *ic) {
    if (!view_ || !view_->getIC() || view_->getIC()->isEmpty()) {
        return;
    }
    pendingCommit_.clear();
    view_->onCandidateSelectRequest(index);
    flushCommit(ic);
    updateUI(ic);
}

bool SunpinyinEngine::sendKeyToView(InputContext *ic, const CKeyEvent &key) {
    if (!view_) {
        return false;
    }

    pendingCommit_.clear();
    const bool used = view_->onKeyEvent(key);
    const bool committed = !pendingCommit_.empty();
    flushCommit(ic);
    if (used || committed) {
        updateUI(ic);
    }
    return used;
}

bool SunpinyinEngine::handleCandidateKeyEvent(KeyEvent &keyEvent) {
    auto *ic = keyEvent.inputContext();
    auto candidateList = ic->inputPanel().candidateList();
    if (!candidateList || candidateList->empty()) {
        return false;
    }

    const auto key = keyEvent.key();
    const auto states = key.states();

    if (states.test(KeyState::Ctrl) && states.test(KeyState::Alt)) {
        const int digit = digitFromKey(key);
        if (digit < 0) {
            return false;
        }
        const int localIndex = digit == 0 ? 9 : digit - 1;
        if (localIndex < candidateList->size()) {
            const auto *word = dynamic_cast<const SunpinyinCandidateWord *>(
                &candidateList->candidate(localIndex));
            if (word) {
                const int index = word->index();
                if (view_ &&
                    index < static_cast<int>(view_->candidateListSize())) {
                    unsigned mask = 0;
                    view_->deleteCandidate(index, mask);
                    view_->updateWindows(mask);
                    updateUI(ic);
                }
            }
        }
        keyEvent.filterAndAccept();
        return true;
    }

    if (!key.hasModifier()) {
        const int digit = key.digit();
        if (digit >= 0) {
            const int localIndex = digit == 0 ? 9 : digit - 1;
            if (localIndex < candidateList->size()) {
                candidateList->candidate(localIndex).select(ic);
            }
            keyEvent.filterAndAccept();
            return true;
        }
    }

    if (key.checkKeyList(instance_->globalConfig().defaultPrevPage())) {
        if (auto *pageable = candidateList->toPageable()) {
            if (pageable->hasPrev()) {
                pageable->prev();
            }
            ic->updateUserInterface(UserInterfaceComponent::InputPanel);
        }
        keyEvent.filterAndAccept();
        return true;
    }

    if (key.checkKeyList(instance_->globalConfig().defaultNextPage())) {
        if (auto *pageable = candidateList->toPageable()) {
            if (pageable->hasNext()) {
                pageable->next();
            }
            ic->updateUserInterface(UserInterfaceComponent::InputPanel);
        }
        keyEvent.filterAndAccept();
        return true;
    }

    return false;
}

bool SunpinyinEngine::handlePunctuation(InputContext *ic, uint32_t unicode) {
    if (!view_) {
        return false;
    }

    auto candidateList = ic->inputPanel().candidateList();
    if (candidateList && !candidateList->empty()) {
        const int index = std::max(candidateList->cursorIndex(), 0);
        if (index < candidateList->size()) {
            candidateList->candidate(index).select(ic);
        }
    }

    if (!view_->getIC() || !view_->getIC()->isEmpty()) {
        updateUI(ic);
        return true;
    }

    auto *punc = punctuation();
    if (!punc) {
        return false;
    }

    auto [puncText, puncAfter] =
        punc->call<IPunctuation::pushPunctuationV2>("zh_CN", ic, unicode);
    if (puncText.empty()) {
        return false;
    }

    size_t cursor = utf8::lengthValidated(puncText);
    if (cursor == utf8::INVALID_LENGTH) {
        cursor = 0;
    }
    commitWithCursor(ic, puncText + puncAfter, cursor);
    return true;
}

void SunpinyinEngine::keyEvent(const InputMethodEntry & /*entry*/,
                               KeyEvent &keyEvent) {
    if (keyEvent.isRelease()) {
        return;
    }
    if (!ensureView()) {
        return;
    }

    auto *ic = keyEvent.inputContext();
    const auto key = keyEvent.key();

    if (handleCandidateKeyEvent(keyEvent)) {
        return;
    }

    const bool composing = view_->getIC() && !view_->getIC()->isEmpty();

    if (key.check(FcitxKey_Return) || key.check(FcitxKey_KP_Enter)) {
        if (!composing) {
            return;
        }
        pendingCommit_.clear();
        std::string text = preeditText();
        text.erase(std::remove(text.begin(), text.end(), ' '), text.end());
        if (!text.empty()) {
            ic->commitString(text);
        }
        view_->clearIC();
        updateUI(ic);
        keyEvent.filterAndAccept();
        return;
    }

    if (key.check(FcitxKey_space)) {
        if (!composing) {
            return;
        }
        if (auto candidateList = ic->inputPanel().candidateList();
            candidateList && !candidateList->empty()) {
            candidateList->candidate(0).select(ic);
        } else {
            sendKeyToView(
                ic, CKeyEvent(FcitxKey_space, ' ', sunpinyinModifiers(key)));
        }
        keyEvent.filterAndAccept();
        return;
    }

    if (isEditingKey(key)) {
        if (!composing) {
            return;
        }
        if (sendKeyToView(
                ic, CKeyEvent(key.sym(), key.sym(), sunpinyinModifiers(key)))) {
            keyEvent.filterAndAccept();
        }
        return;
    }

    const auto states = key.states();
    const bool hasCtrl = states.test(KeyState::Ctrl);
    const bool hasAlt = states.test(KeyState::Alt);
    const bool hasSuper = states.test(KeyState::Super);
    const bool ctrlMove =
        hasCtrl &&
        (key.check(FcitxKey_Left) || key.check(FcitxKey_Right) ||
         key.check(FcitxKey_Home) || key.check(FcitxKey_End) ||
         key.check(FcitxKey_BackSpace) || key.check(FcitxKey_Delete));
    if ((hasCtrl || hasAlt || hasSuper) && !ctrlMove) {
        return;
    }
    if (ctrlMove) {
        if (composing &&
            sendKeyToView(
                ic, CKeyEvent(key.sym(), key.sym(), sunpinyinModifiers(key)))) {
            keyEvent.filterAndAccept();
        }
        return;
    }
    if (key.isKeyPad()) {
        return;
    }

    const uint32_t unicode = Key::keySymToUnicode(key.sym());
    if (!unicode || unicode >= 0x80) {
        return;
    }

    const bool letter = (unicode >= 'a' && unicode <= 'z') ||
                        (unicode >= 'A' && unicode <= 'Z');
    const bool punctuation =
        std::ispunct(static_cast<unsigned char>(unicode)) != 0;
    const bool semicolonSpecial =
        unicode == ';' && composing && *config_.useShuangpin &&
        (*config_.shuangpinScheme == SunpinyinShuangpinScheme::MS2003 ||
         *config_.shuangpinScheme == SunpinyinShuangpinScheme::ZIGUANG);
    const bool separatorSpecial = unicode == '\'' && composing;

    if (punctuation && !*config_.processPunc && !semicolonSpecial &&
        !separatorSpecial) {
        if (handlePunctuation(ic, unicode)) {
            keyEvent.filterAndAccept();
            return;
        }
    }

    if (!letter && !punctuation) {
        return;
    }

    uint32_t value = unicode;
    if (value >= 'A' && value <= 'Z') {
        value += 'a' - 'A';
    }
    if (sendKeyToView(ic,
                      CKeyEvent(key.sym(), value, sunpinyinModifiers(key)))) {
        keyEvent.filterAndAccept();
    }
}

void SunpinyinWinHandler::commit(const TWCHAR *str) {
    engine_->setCommitText(str);
}

void SunpinyinWinHandler::updatePreedit(const IPreeditString * /*ppd*/) {}

void SunpinyinWinHandler::updateCandidates(const ICandidateList * /*pcl*/) {}

void SunpinyinWinHandler::updateStatus(int /*key*/, int /*value*/) {}

} // namespace fcitx

FCITX_ADDON_FACTORY_V2(sunpinyin, fcitx::SunpinyinEngineFactory);
