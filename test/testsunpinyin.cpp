/*
 * SPDX-FileCopyrightText: 2021-2021 CSSlayer <wengxt@gmail.com>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "testdir.h"
#include "testfrontend_public.h"
#include <algorithm>
#include <fcitx-config/rawconfig.h>
#include <fcitx-utils/eventdispatcher.h>
#include <fcitx-utils/key.h>
#include <fcitx-utils/keysym.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/macros.h>
#include <fcitx-utils/testing.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputmethodgroup.h>
#include <fcitx/inputmethodmanager.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <filesystem>
#include <string>
#include <string_view>
#include <unistd.h>

using namespace fcitx;

namespace {

std::string setupHome() {
    auto path = std::filesystem::temp_directory_path() /
                ("fcitx5-sunpinyin-test-" + std::to_string(getpid()));
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    setenv("HOME", path.c_str(), 1);
    return path.string();
}

void setupInputMethod(Instance *instance) {
    auto defaultGroup = instance->inputMethodManager().currentGroup();
    defaultGroup.inputMethodList().clear();
    defaultGroup.inputMethodList().push_back(
        InputMethodGroupItem("keyboard-us"));
    defaultGroup.inputMethodList().push_back(InputMethodGroupItem("sunpinyin"));
    defaultGroup.setDefaultInputMethod("");
    instance->inputMethodManager().setGroup(defaultGroup);
}

void typeText(AddonInstance *testfrontend, ICUUID uuid, std::string_view text) {
    for (const char c : text) {
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key(static_cast<KeySym>(c)), false));
    }
}

std::string preedit(InputContext *ic) {
    return ic->inputPanel().preedit().toString();
}

void testQuanpin(Instance *instance) {
    instance->eventDispatcher().schedule([instance]() {
        auto *sunpinyin = instance->addonManager().addon("sunpinyin", true);
        FCITX_ASSERT(sunpinyin);
        RawConfig config;
        config.setValueByPath("UseShuangpin", "False");
        config.setValueByPath("ProcessPunc", "False");
        sunpinyin->setConfig(config);
        setupInputMethod(instance);

        auto *testfrontend = instance->addonManager().addon("testfrontend");
        FCITX_ASSERT(testfrontend);
        const auto uuid =
            testfrontend->call<ITestFrontend::createInputContext>("testapp");
        auto *ic = instance->inputContextManager().findByUUID(uuid);
        FCITX_ASSERT(ic);
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key("Control+space"), false));
        FCITX_ASSERT(instance->inputMethod(ic) == "sunpinyin");

        typeText(testfrontend, uuid, "ni");
        FCITX_ASSERT(preedit(ic).find("ni") != std::string::npos);
        auto candidateList = ic->inputPanel().candidateList();
        FCITX_ASSERT(candidateList);
        FCITX_ASSERT(!candidateList->empty());
        const auto candidate = candidateList->candidate(0).text().toString();
        testfrontend->call<ITestFrontend::pushCommitExpectation>(candidate);
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key("space"), false));
        FCITX_ASSERT(preedit(ic).empty());

        typeText(testfrontend, uuid, "nihao");
        auto text = preedit(ic);
        FCITX_ASSERT(!text.empty());
        text.erase(std::remove(text.begin(), text.end(), ' '), text.end());
        testfrontend->call<ITestFrontend::pushCommitExpectation>(text);
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key(FcitxKey_Return), false));
        FCITX_ASSERT(preedit(ic).empty());

        testfrontend->call<ITestFrontend::pushCommitExpectation>("，");
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key(static_cast<KeySym>(',')), false));
        FCITX_ASSERT(preedit(ic).empty());

        typeText(testfrontend, uuid, "ni");
        auto beforeBackspace = preedit(ic);
        FCITX_ASSERT(!beforeBackspace.empty());
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key(FcitxKey_BackSpace), false));
        FCITX_ASSERT(preedit(ic).size() < beforeBackspace.size());
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key(FcitxKey_Escape), false));
        FCITX_ASSERT(preedit(ic).empty());

        typeText(testfrontend, uuid, "ni");
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key(FcitxKey_Escape), false));
        FCITX_ASSERT(preedit(ic).empty());

        typeText(testfrontend, uuid, "ni");
        candidateList = ic->inputPanel().candidateList();
        FCITX_ASSERT(candidateList);
        FCITX_ASSERT(candidateList->size() > 1);
        const auto second = candidateList->candidate(1).text().toString();
        testfrontend->call<ITestFrontend::pushCommitExpectation>(second);
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key(static_cast<KeySym>('2')), false));
        FCITX_ASSERT(preedit(ic).empty());

        typeText(testfrontend, uuid, "ni");
        candidateList = ic->inputPanel().candidateList();
        FCITX_ASSERT(candidateList);
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key("Control+Alt+1"), false));
        FCITX_ASSERT(!preedit(ic).empty());
        FCITX_ASSERT(ic->inputPanel().candidateList());
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key(FcitxKey_Escape), false));

        instance->deactivate();
    });
}

void testProcessPunctuation(Instance *instance) {
    instance->eventDispatcher().schedule([instance]() {
        auto *sunpinyin = instance->addonManager().addon("sunpinyin", true);
        FCITX_ASSERT(sunpinyin);
        RawConfig config;
        config.setValueByPath("UseShuangpin", "False");
        config.setValueByPath("ProcessPunc", "True");
        sunpinyin->setConfig(config);

        auto *testfrontend = instance->addonManager().addon("testfrontend");
        const auto uuid =
            testfrontend->call<ITestFrontend::createInputContext>("testapp");
        auto *ic = instance->inputContextManager().findByUUID(uuid);
        FCITX_ASSERT(ic);
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key("Control+space"), false));
        FCITX_ASSERT(instance->inputMethod(ic) == "sunpinyin");

        testfrontend->call<ITestFrontend::pushCommitExpectation>("，");
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key(static_cast<KeySym>(',')), false));
        FCITX_ASSERT(preedit(ic).empty());

        config.setValueByPath("ProcessPunc", "False");
        sunpinyin->setConfig(config);
        instance->deactivate();
    });
}

void testShuangpin(Instance *instance) {
    instance->eventDispatcher().schedule([instance]() {
        auto *sunpinyin = instance->addonManager().addon("sunpinyin", true);
        FCITX_ASSERT(sunpinyin);
        RawConfig config;
        config.setValueByPath("UseShuangpin", "True");
        config.setValueByPath("ShuangpinScheme", "MS2003");
        sunpinyin->setConfig(config);

        auto *testfrontend = instance->addonManager().addon("testfrontend");
        const auto uuid =
            testfrontend->call<ITestFrontend::createInputContext>("testapp");
        auto *ic = instance->inputContextManager().findByUUID(uuid);
        FCITX_ASSERT(ic);
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key("Control+space"), false));
        FCITX_ASSERT(instance->inputMethod(ic) == "sunpinyin");

        typeText(testfrontend, uuid, "ni");
        FCITX_ASSERT(!preedit(ic).empty());
        auto candidateList = ic->inputPanel().candidateList();
        FCITX_ASSERT(candidateList);
        FCITX_ASSERT(!candidateList->empty());
        const auto candidate = candidateList->candidate(0).text().toString();
        testfrontend->call<ITestFrontend::pushCommitExpectation>(candidate);
        FCITX_ASSERT(testfrontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key("space"), false));
        FCITX_ASSERT(preedit(ic).empty());

        config.setValueByPath("UseShuangpin", "False");
        sunpinyin->setConfig(config);
        instance->deactivate();
    });
}

} // namespace

int main() {
    setupTestingEnvironment(TESTING_BINARY_DIR, {TESTING_BINARY_DIR "/src"},
                            {TESTING_BINARY_DIR "/test"});
    setupHome();
    char arg0[] = "testsunpinyin";
    char arg1[] = "--disable=all";
    char arg2[] = "--enable=testim,testfrontend,sunpinyin";
    char *argv[] = {arg0, arg1, arg2};
    fcitx::Log::setLogRule("default=4,sunpinyin=5");
    Instance instance(FCITX_ARRAY_SIZE(argv), argv);
    instance.addonManager().registerDefaultLoader(nullptr);

    testQuanpin(&instance);
    testProcessPunctuation(&instance);
    testShuangpin(&instance);

    instance.eventDispatcher().schedule([&instance]() { instance.exit(); });
    instance.exec();

    return 0;
}
