#include <unity.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "../support/FakeChannel.h"
#include "../support/ImageMessages.h"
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
    TEST_ASSERT_EQUAL_STRING("Città", f.link.apps()[0].name.c_str());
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

constexpr char kLeftDown[] = "{\"t\":\"button\",\"v\":\"left\",\"down\":true}\n";
constexpr char kLeftUp[] = "{\"t\":\"button\",\"v\":\"left\",\"down\":false}\n";
constexpr char kRightClick[] =
    "{\"t\":\"button\",\"v\":\"right\",\"down\":true}\n{\"t\":\"button\",\"v\":\"right\",\"down\":false}\n";

/// Trackpad con il PC collegato e una lettura ogni 10 ms.
struct PadFixture : Fixture {
    Trackpad pad{link};
    uint32_t now = 1000;

    PadFixture() {
        receive(kState, now);
        channel.sent.clear();
    }
    void wait(uint32_t ms) {
        for (const uint32_t end = now + ms; now < end; now += 10) pad.update(now);
    }
    void track(int count, int x, int y) {
        pad.track({{x, y}, {x + 60, y}}, count, now);
        wait(10);
    }
    void tap(int count = 1) {
        pad.begin(now);
        for (int i = 0; i < 5; ++i) track(count, 50, 50);
        pad.end(now);
    }
    /// Un dito che parte da 50 e si sposta di `step` pixel a ogni lettura.
    void drag(int readings, int step) {
        pad.begin(now);
        for (int i = 0; i <= readings; ++i) track(1, 50 + step * i, 50);
    }
    std::string take() { return std::exchange(channel.sent, ""); }
};

/// Spostamenti orizzontali inviati.
std::vector<int> steps(const std::string& sent) {
    std::vector<int> found;
    for (size_t at = sent.find("\"x\":"); at != std::string::npos; at = sent.find("\"x\":", at + 1)) {
        found.push_back(std::atoi(sent.c_str() + at + 4));
    }
    return found;
}

int total(const std::string& sent) {
    int sum = 0;
    for (const int step : steps(sent)) sum += step;
    return sum;
}

void test_trackpad_taps_are_clicks() {
    PadFixture f;
    f.tap();
    TEST_ASSERT_EQUAL_STRING(kLeftDown, f.take().c_str());
    f.wait(Trackpad::kDragWindowMs + 10);
    TEST_ASSERT_EQUAL_STRING(kLeftUp, f.take().c_str());

    f.tap();  // Due tocchi rapidi: un doppio clic.
    f.wait(100);
    f.tap();
    f.wait(1000);
    TEST_ASSERT_EQUAL_STRING((std::string(kLeftDown) + kLeftUp + kLeftDown + kLeftUp).c_str(),
                             f.take().c_str());

    f.pad.begin(f.now);  // Due dita non arrivano e non si alzano mai insieme.
    f.track(1, 50, 50);
    f.track(2, 50, 50);
    f.track(2, 51, 50);
    f.track(1, 111, 50);
    f.track(1, 125, 60);
    f.pad.end(f.now);
    f.wait(1000);
    TEST_ASSERT_EQUAL_STRING(kRightClick, f.take().c_str());

    f.pad.begin(f.now);  // Un tocco lungo non è un clic.
    f.track(1, 50, 50);
    f.now += Trackpad::kTapMs;
    f.pad.end(f.now);
    f.wait(1000);
    TEST_ASSERT_EQUAL_STRING("", f.take().c_str());
}

void test_trackpad_drags_after_a_tap() {
    PadFixture f;
    f.tap();
    f.wait(100);
    f.drag(100, 2);
    std::string sent = f.take();
    TEST_ASSERT_EQUAL(0, sent.find(kLeftDown));
    TEST_ASSERT_EQUAL(std::string::npos, sent.find(kLeftUp));
    TEST_ASSERT_GREATER_THAN(100, total(sent));
    // La pressione si ripete, così il PC sa che la scheda è ancora lì.
    TEST_ASSERT_NOT_EQUAL(std::string::npos, sent.find(kLeftDown, 1));
    f.pad.end(f.now);
    TEST_ASSERT_EQUAL_STRING(kLeftUp, f.take().c_str());
    f.wait(1000);
    TEST_ASSERT_EQUAL_STRING("", f.take().c_str());

    f.drag(50, 2);  // Senza il tocco prima, si muove soltanto.
    f.pad.end(f.now);
    TEST_ASSERT_EQUAL(std::string::npos, f.take().find("button"));
}

void test_trackpad_never_leaves_the_button_down() {
    PadFixture f;
    f.tap();
    f.drag(20, 3);
    f.take();
    f.pad.cancel();  // Tocco interrotto o app chiusa.
    TEST_ASSERT_EQUAL_STRING(kLeftUp, f.take().c_str());

    f.tap();
    f.drag(20, 3);
    f.take();
    f.channel.full = true;  // Il rilascio non parte subito, ma non va perso.
    f.pad.end(f.now);
    f.wait(50);
    f.channel.full = false;
    f.wait(20);
    TEST_ASSERT_EQUAL_STRING(kLeftUp, f.take().c_str());

    f.tap();
    f.track(1, 50, 50);
    f.pad.begin(f.now);
    f.track(1, 50, 50);
    f.track(2, 50, 50);  // Un secondo dito interrompe il trascinamento.
    TEST_ASSERT_NOT_EQUAL(std::string::npos, (f.wait(10), f.take()).find(kLeftUp));
}

void test_trackpad_moves_faster_with_speed_and_scrolls() {
    PadFixture f;
    f.drag(100, 1);
    f.pad.end(f.now);
    const int slow = total(f.take());
    f.drag(10, 10);
    f.pad.end(f.now);
    const int fast = total(f.take());
    TEST_ASSERT_GREATER_THAN(90, slow);
    TEST_ASSERT_GREATER_THAN(2 * slow, fast);

    f.pad.begin(f.now);
    for (int i = 0; i < 20; ++i) f.track(2, 50, 200 - 5 * i);
    f.track(1, 50, 20);  // Il dito rimasto non muove il puntatore.
    f.track(1, 90, 20);
    f.pad.end(f.now);
    const std::string sent = f.take();
    TEST_ASSERT_EQUAL(0, sent.find("{\"t\":\"scroll\",\"v\":-120}"));
    TEST_ASSERT_EQUAL(std::string::npos, sent.find("move"));
}

int notches(const std::string& sent) {
    int count = 0;
    const std::string message = "{\"t\":\"scroll\",\"v\":120}";
    for (size_t at = sent.find(message); at != std::string::npos; at = sent.find(message, at + 1)) ++count;
    return count;
}

/// Due dita vicine: il touch a tratti ne vede una sola, ma si continua a scorrere.
void test_trackpad_scrolls_with_close_fingers() {
    PadFixture f;
    f.pad.begin(f.now);
    f.track(1, 50, 50);
    TEST_ASSERT_FALSE(f.pad.twoFingers());
    for (int i = 0; i < 40; ++i) f.track(i % 10 < 3 ? 2 : 1, 50, 50 + 4 * i);
    TEST_ASSERT_TRUE(f.pad.twoFingers());
    f.pad.end(f.now);
    const std::string sent = f.take();
    TEST_ASSERT_GREATER_OR_EQUAL(4, notches(sent));
    TEST_ASSERT_EQUAL(std::string::npos, sent.find("move"));
    TEST_ASSERT_EQUAL(std::string::npos, sent.find("button"));
}

/// Il touch aggiorna il punto più di rado delle letture: il puntatore deve restare fluido.
void test_trackpad_smooths_a_slow_touch_panel() {
    PadFixture f;
    f.pad.begin(f.now);
    for (int i = 0; i < 60; ++i) f.track(1, 20 + i / 3 * 9, 50);
    const std::vector<int> moves = steps(f.take());
    TEST_ASSERT_GREATER_THAN(40, moves.size());  // Si muove a ogni lettura, non una su tre.
    const auto [low, high] = std::minmax_element(moves.begin() + 20, moves.end());
    TEST_ASSERT_LESS_THAN(4 * *low, *high);
}

void test_images_arrive_in_pieces() {
    Fixture f;
    f.receive(kState, 1000);
    f.channel.sent.clear();
    std::string data;
    for (int i = 0; i < 10001; ++i) data += static_cast<char>(i * 7 + i / 256);
    const std::vector<std::string> messages = imageMessages(3, data, "2027-01-01 10.00.00");
    size_t confirms = 0;
    for (size_t i = 0; i < messages.size(); ++i) {
        f.receive(messages[i].c_str(), 1000);
        if (i == 4) f.receive(messages[2].c_str(), 1000);  // Ripetuto: si ignora.
        confirms += f.channel.sent.empty() ? 0 : 1;
        if (i == 4) TEST_ASSERT_EQUAL_STRING("{\"t\":\"got\",\"id\":3,\"v\":2880}\n", f.channel.sent.c_str());
        if (i + 1 < messages.size()) {
            TEST_ASSERT_TRUE(f.channel.sent.size() < 80);
            f.channel.sent.clear();
        }
    }
    TEST_ASSERT_EQUAL(4, confirms);
    TEST_ASSERT_EQUAL_STRING("{\"t\":\"got\",\"id\":3,\"v\":10001}\n", f.channel.sent.c_str());
    TEST_ASSERT_NULL(f.link.takePreview().get());
    const std::unique_ptr<PcImage> photo = f.link.takePhoto();
    TEST_ASSERT_NOT_NULL(photo.get());
    TEST_ASSERT_EQUAL_STRING("2027-01-01 10.00.00", photo->name.c_str());
    TEST_ASSERT_TRUE(data == std::string(reinterpret_cast<char*>(photo->data.get()), photo->size));
    TEST_ASSERT_NULL(f.link.takePhoto().get());
}

void test_incomplete_or_absurd_images_are_dropped() {
    Fixture f;
    f.receive(kState, 1000);
    const std::vector<std::string> messages = imageMessages(1, std::string(2000, 'x'));
    f.receive(messages[0].c_str(), 1000);
    f.receive(messages[2].c_str(), 1000);  // Manca il primo pezzo.
    TEST_ASSERT_NULL(f.link.takePreview().get());
    f.receive("{\"t\":\"image\",\"id\":2,\"size\":99000000}\n", 1000);
    f.receive("{\"t\":\"data\",\"id\":2,\"at\":0,\"v\":\"AAAA\"}\n", 1000);
    f.receive("{\"t\":\"image\",\"id\":3,\"size\":2}\n", 1000);
    f.receive("{\"t\":\"data\",\"id\":3,\"at\":0,\"v\":\"AAAA\"}\n", 1000);  // Più del previsto.
    f.receive("{\"t\":\"data\",\"id\":3,\"at\":0,\"v\":\"%%%%\"}\n", 1000);
    TEST_ASSERT_NULL(f.link.takePreview().get());
}

void test_reads_time_and_keeps_counting() {
    Fixture f;
    TEST_ASSERT_FALSE(f.link.clock().known());
    f.receive("{\"t\":\"time\",\"v\":1798918199}\n", 500);  // 2027-01-02 19:29:59
    TEST_ASSERT_TRUE(f.link.clock().known());
    LocalTime time = f.link.clock().time();
    TEST_ASSERT_EQUAL(2027, time.year);
    TEST_ASSERT_EQUAL(1, time.month);
    TEST_ASSERT_EQUAL(2, time.day);
    TEST_ASSERT_EQUAL(5, time.weekday);
    TEST_ASSERT_EQUAL(19, time.hour);
    TEST_ASSERT_EQUAL(29, time.minute);
    f.link.update(1400);
    TEST_ASSERT_EQUAL(59, f.link.clock().time().second);
    f.link.update(1500);
    TEST_ASSERT_EQUAL(30, f.link.clock().time().minute);
    for (uint32_t ms = 1500; ms <= 1500 + 86400000U; ms += 400000) f.link.update(ms);
    TEST_ASSERT_FALSE(f.link.connected());  // Senza PC l'ora prosegue.
    TEST_ASSERT_EQUAL(3, f.link.clock().time().day);
    TEST_ASSERT_EQUAL(6, f.link.clock().time().weekday);
    f.receive("{\"t\":\"time\",\"v\":1835395200}\n", 90000000);  // Anno bisestile.
    time = f.link.clock().time();
    TEST_ASSERT_EQUAL(29, time.day);
    TEST_ASSERT_EQUAL(2, time.month);
    f.receive("{\"t\":\"time\",\"v\":\"ieri\"}\n{\"t\":\"time\"}\n", 90000000);
    TEST_ASSERT_EQUAL(29, f.link.clock().time().day);
}

void test_reads_alerts() {
    Fixture f;
    const uint32_t before = f.link.alertRevision();
    f.receive("{\"t\":\"alert\",\"v\":\"boh\",\"folder\":\"x\"}\n");
    TEST_ASSERT_EQUAL(before, f.link.alertRevision());
    f.receive("{\"t\":\"alert\",\"v\":\"permission\",\"folder\":\"Casa\"}\n");
    TEST_ASSERT_NOT_EQUAL(before, f.link.alertRevision());
    TEST_ASSERT_TRUE(f.link.alert().kind == AlertKind::Permission);
    TEST_ASSERT_EQUAL_STRING("Casa", f.link.alert().folder.c_str());
    f.receive("{\"t\":\"alert\",\"v\":\"done\"}\n");
    TEST_ASSERT_TRUE(f.link.alert().kind == AlertKind::Done);
    TEST_ASSERT_EQUAL_STRING("", f.link.alert().folder.c_str());
}

void test_app_kinds_are_optional() {
    Fixture f;
    f.receive("{\"t\":\"apps\",\"names\":[\"A\",\"B\",\"C\"],\"kinds\":\"pka\"}\n");
    TEST_ASSERT_TRUE(f.link.apps()[0].kind == AppKind::Program);
    TEST_ASSERT_TRUE(f.link.apps()[1].kind == AppKind::Keys);
    TEST_ASSERT_TRUE(f.link.apps()[2].kind == AppKind::Action);
    // Un programma precedente non li manda, uno futuro può aggiungerne.
    f.receive("{\"t\":\"apps\",\"names\":[\"A\",\"B\",\"C\"],\"kinds\":\"z\"}\n");
    for (const PcApp& app : f.link.apps()) TEST_ASSERT_TRUE(app.kind == AppKind::Program);
}

void test_track_and_cover_last_until_the_pc_leaves() {
    Fixture f;
    f.receive(kState);
    TEST_ASSERT_FALSE(f.link.track().known);
    f.receive("{\"t\":\"track\",\"playing\":true,\"title\":\"Uno\",\"artist\":\"Anna\"}\n");
    TEST_ASSERT_TRUE(f.link.track().known);
    TEST_ASSERT_TRUE(f.link.track().playing);
    TEST_ASSERT_EQUAL_STRING("Uno", f.link.track().title.c_str());

    f.receive("{\"t\":\"image\",\"id\":7,\"size\":3,\"cover\":true}\n");
    f.receive("{\"t\":\"data\",\"id\":7,\"at\":0,\"v\":\"QUJD\"}\n");
    TEST_ASSERT_NOT_NULL(f.link.cover().get());
    TEST_ASSERT_EQUAL(3, f.link.cover()->size);
    TEST_ASSERT_NULL(f.link.takePreview().get());  // Non è un'immagine della webcam.

    f.receive("{\"t\":\"track\"}\n");
    TEST_ASSERT_FALSE(f.link.track().known);
    f.receive("{\"t\":\"track\",\"playing\":false,\"title\":\"Due\"}\n");
    TEST_ASSERT_TRUE(f.link.track().known);
    f.link.update(60000);
    TEST_ASSERT_FALSE(f.link.track().known);
    TEST_ASSERT_NULL(f.link.cover().get());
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
    RUN_TEST(test_trackpad_drags_after_a_tap);
    RUN_TEST(test_trackpad_never_leaves_the_button_down);
    RUN_TEST(test_trackpad_scrolls_with_close_fingers);
    RUN_TEST(test_trackpad_smooths_a_slow_touch_panel);
    RUN_TEST(test_trackpad_moves_faster_with_speed_and_scrolls);
    RUN_TEST(test_images_arrive_in_pieces);
    RUN_TEST(test_incomplete_or_absurd_images_are_dropped);
    RUN_TEST(test_reads_time_and_keeps_counting);
    RUN_TEST(test_reads_alerts);
    RUN_TEST(test_app_kinds_are_optional);
    RUN_TEST(test_track_and_cover_last_until_the_pc_leaves);
    return UNITY_END();
}
