#include <unity.h>

#include <cstdlib>
#include <cstring>

#include "../support/FakeChannel.h"
#include "PcLink.h"
#include "Trackpad.h"

namespace {
constexpr char kHello[] = "{\"t\":\"hello\",\"v\":1}\n";
constexpr char kState[] =
    "{\"t\":\"state\",\"cpu\":12,\"ram\":58,\"temp\":47,\"gpu\":18,\"gputemp\":46,"
    "\"vol\":40,\"mute\":true,\"bri\":70}\n";

struct Fixture {
    FakeChannel channel;
    PcLink link{channel};
    void receive(const std::string& text, uint32_t now = 0) {
        channel.receive(text);
        link.update(now);
    }
};
}  // namespace

void setUp() {}
void tearDown() {}

void test_says_hello_until_the_pc_answers() {
    Fixture f;
    f.link.update(0);
    f.link.update(100);
    TEST_ASSERT_EQUAL_STRING(kHello, f.channel.sent.c_str());
    f.link.update(PcLink::kHelloIntervalMs);
    TEST_ASSERT_EQUAL_STRING((std::string(kHello) + kHello).c_str(), f.channel.sent.c_str());
    f.receive(kState, 2100);
    f.channel.sent.clear();
    f.link.update(2100 + PcLink::kHelloIntervalMs);
    TEST_ASSERT_EQUAL_STRING("", f.channel.sent.c_str());
}

void test_reads_state() {
    Fixture f;
    f.receive(kState);
    TEST_ASSERT_TRUE(f.link.connected());
    TEST_ASSERT_EQUAL(12, f.link.state().cpu);
    TEST_ASSERT_EQUAL(58, f.link.state().ram);
    TEST_ASSERT_EQUAL(47, f.link.state().temperature);
    TEST_ASSERT_EQUAL(18, f.link.state().gpu);
    TEST_ASSERT_EQUAL(46, f.link.state().gpuTemperature);
    TEST_ASSERT_EQUAL(40, f.link.state().volume);
    TEST_ASSERT_EQUAL(70, f.link.state().brightness);
    TEST_ASSERT_TRUE(f.link.state().mute);
}

void test_missing_values_are_unknown() {
    Fixture f;
    f.receive("{\"t\":\"state\",\"cpu\":5,\"temp\":null}\n");
    TEST_ASSERT_EQUAL(5, f.link.state().cpu);
    TEST_ASSERT_EQUAL(kUnknown, f.link.state().temperature);
    TEST_ASSERT_EQUAL(kUnknown, f.link.state().gpu);
    TEST_ASSERT_EQUAL(kUnknown, f.link.state().gpuTemperature);
    TEST_ASSERT_EQUAL(kUnknown, f.link.state().brightness);
}

void test_message_split_across_updates() {
    Fixture f;
    const std::string text = kState;
    f.receive(text.substr(0, 20));
    TEST_ASSERT_EQUAL(0, f.link.stateRevision());
    f.receive(text.substr(20));
    TEST_ASSERT_EQUAL(1, f.link.stateRevision());
}

void test_ignores_garbage_and_recovers() {
    Fixture f;
    f.receive("log del firmware\n{\"t\":\"sta\n{\"t\":\"future\"}\n[1]\n\n");
    TEST_ASSERT_FALSE(f.link.connected());
    f.receive("{" + std::string(PcLink::kMaxLine * 2, 'x') + "\n" + kState);
    TEST_ASSERT_EQUAL(1, f.link.stateRevision());
}

void test_reads_apps_up_to_the_limit() {
    Fixture f;
    std::string text = "{\"t\":\"apps\",\"names\":[\"Città\"";
    for (int i = 0; i < 20; ++i) text += ",\"a\"";
    f.receive(text + "]}\n");
    TEST_ASSERT_EQUAL(PcLink::kMaxApps, f.link.apps().size());
    TEST_ASSERT_EQUAL_STRING("Città", f.link.apps()[0].c_str());
}

void test_reads_claude_usage() {
    Fixture f;
    f.receive(
        "{\"t\":\"claude\",\"error\":\"\",\"session\":{\"pct\":6,\"reset\":\"19:50\"},"
        "\"week\":{\"pct\":3,\"reset\":\"dom 10:00\"}}\n");
    TEST_ASSERT_EQUAL(6, f.link.claude().session.percent);
    TEST_ASSERT_EQUAL_STRING("dom 10:00", f.link.claude().week.reset.c_str());
    f.receive("{\"t\":\"claude\",\"error\":\"Accesso scaduto\"}\n");
    TEST_ASSERT_EQUAL_STRING("Accesso scaduto", f.link.claude().error.c_str());
    TEST_ASSERT_EQUAL(kUnknown, f.link.claude().session.percent);
}

void test_disconnects_after_timeout() {
    Fixture f;
    f.receive(kState, 1000);
    f.link.update(1000 + PcLink::kTimeoutMs - 1);
    TEST_ASSERT_TRUE(f.link.connected());
    f.link.update(1000 + PcLink::kTimeoutMs);
    TEST_ASSERT_FALSE(f.link.connected());
}

void test_sends_commands_only_when_connected() {
    Fixture f;
    TEST_ASSERT_FALSE(f.link.setVolume(10));
    f.receive(kState);
    f.channel.sent.clear();
    TEST_ASSERT_TRUE(f.link.setVolume(10));
    TEST_ASSERT_TRUE(f.link.setMute(false));
    TEST_ASSERT_TRUE(f.link.setBrightness(80));
    TEST_ASSERT_TRUE(f.link.launch(2));
    TEST_ASSERT_TRUE(f.link.pressMedia(MediaKey::PlayPause));
    TEST_ASSERT_EQUAL_STRING(
        "{\"t\":\"volume\",\"v\":10}\n{\"t\":\"mute\",\"v\":false}\n"
        "{\"t\":\"brightness\",\"v\":80}\n{\"t\":\"launch\",\"v\":2}\n"
        "{\"t\":\"media\",\"v\":\"playpause\"}\n",
        f.channel.sent.c_str());
}

/// Trackpad con il PC collegato e una lettura ogni 10 ms.
struct PadFixture : Fixture {
    Trackpad pad{link};
    uint32_t now = 1000;

    PadFixture() {
        receive(kState, now);
        channel.sent.clear();
        pad.begin(now);
    }
    void track(int count, int x, int y) {
        pad.track({{x, y}, {x + 60, y}}, count, now);
        now += 10;
    }
    void end() { pad.end(now); }
    const char* sent() const { return channel.sent.c_str(); }
};

void test_trackpad_taps_are_clicks() {
    PadFixture one;
    one.track(1, 50, 50);
    one.track(1, 52, 49);
    one.end();
    TEST_ASSERT_EQUAL_STRING("{\"t\":\"click\",\"v\":\"left\"}\n", one.sent());

    PadFixture two;  // Le dita non arrivano e non si alzano mai insieme.
    two.track(1, 50, 50);
    two.track(2, 50, 50);
    two.track(2, 51, 50);
    two.track(1, 111, 50);
    two.track(1, 125, 60);
    two.end();
    TEST_ASSERT_EQUAL_STRING("{\"t\":\"click\",\"v\":\"right\"}\n", two.sent());

    PadFixture slow;
    slow.track(1, 50, 50);
    slow.now += Trackpad::kTapMs;
    slow.end();
    TEST_ASSERT_EQUAL_STRING("", slow.sent());
}

void test_trackpad_moves_faster_with_speed_and_scrolls() {
    PadFixture slow;
    for (int i = 0; i <= 50; ++i) slow.track(1, 50 + i, 50);
    slow.end();
    PadFixture fast;
    for (int i = 0; i <= 5; ++i) fast.track(1, 50 + 10 * i, 50);
    fast.end();
    const auto total = [](const std::string& sent) {
        int sum = 0;
        for (size_t at = sent.find("\"x\":"); at != std::string::npos; at = sent.find("\"x\":", at + 1)) {
            sum += std::atoi(sent.c_str() + at + 4);
        }
        return sum;
    };
    TEST_ASSERT_NULL(std::strstr(slow.sent(), "click"));
    TEST_ASSERT_GREATER_THAN(40, total(slow.channel.sent));
    TEST_ASSERT_GREATER_THAN(2 * total(slow.channel.sent), total(fast.channel.sent));

    PadFixture scroll;
    scroll.track(2, 50, 50);
    scroll.track(2, 50, 40);
    scroll.track(1, 50, 20);  // Il dito rimasto non muove il puntatore.
    scroll.track(1, 90, 20);
    scroll.end();
    TEST_ASSERT_EQUAL_STRING("{\"t\":\"scroll\",\"v\":-40}\n", scroll.sent());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_says_hello_until_the_pc_answers);
    RUN_TEST(test_reads_state);
    RUN_TEST(test_missing_values_are_unknown);
    RUN_TEST(test_message_split_across_updates);
    RUN_TEST(test_ignores_garbage_and_recovers);
    RUN_TEST(test_reads_apps_up_to_the_limit);
    RUN_TEST(test_reads_claude_usage);
    RUN_TEST(test_disconnects_after_timeout);
    RUN_TEST(test_sends_commands_only_when_connected);
    RUN_TEST(test_trackpad_taps_are_clicks);
    RUN_TEST(test_trackpad_moves_faster_with_speed_and_scrolls);
    return UNITY_END();
}
