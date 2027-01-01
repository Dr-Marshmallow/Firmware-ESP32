#include <unity.h>

#include <string>
#include <vector>

#include "AppManager.h"

struct AppContext {
    std::vector<std::string> events;
    AppManager* manager = nullptr;
    bool closeOnTick = false;
};

namespace {
class FakeApp : public App {
public:
    explicit FakeApp(AppContext& context) : context_(context) {}
    ~FakeApp() override { context_.events.push_back("destroy"); }
    void onStart(lv_obj_t*) override { context_.events.push_back("start"); }
    void onTick(uint32_t) override {
        context_.events.push_back("tick");
        if (context_.closeOnTick) context_.manager->close();
    }
    void onStop() override { context_.events.push_back("stop"); }

private:
    AppContext& context_;
};

class FakeHost : public AppHost {
public:
    explicit FakeHost(AppContext& context) : context_(context) {}
    lv_obj_t* openAppView(const AppDescriptor& app) override {
        context_.events.push_back(std::string("view:") + app.id);
        return nullptr;
    }
    void closeAppView() override { context_.events.push_back("home"); }

private:
    AppContext& context_;
};

std::unique_ptr<App> failToCreate(AppContext&) { return nullptr; }

const AppDescriptor kApps[] = {
    {"one", "One", "", makeApp<FakeApp>},
    {"two", "Two", "", makeApp<FakeApp>},
    {"broken", "Broken", "", failToCreate},
};

struct Fixture {
    AppContext context;
    FakeHost host{context};
    AppManager manager{kApps, 3, context, host};
    Fixture() { context.manager = &manager; }

    void expect(const std::vector<std::string>& expected) {
        TEST_ASSERT_TRUE(expected == context.events);
        context.events.clear();
    }
};
}  // namespace

void setUp() {}
void tearDown() {}

void test_open_is_deferred_until_update() {
    Fixture f;
    TEST_ASSERT_TRUE(f.manager.open("one"));
    f.expect({});
    f.manager.update(0);
    f.expect({"view:one", "start", "tick"});
    TEST_ASSERT_EQUAL_STRING("one", f.manager.current()->id);
}

void test_close_removes_view_before_destroying_app() {
    Fixture f;
    f.manager.open("one");
    f.manager.update(0);
    f.context.events.clear();
    f.manager.close();
    f.manager.update(1);
    f.expect({"stop", "home", "destroy"});
    TEST_ASSERT_NULL(f.manager.current());
}

void test_app_can_close_itself() {
    Fixture f;
    f.context.closeOnTick = true;
    f.manager.open("one");
    f.manager.update(0);
    f.expect({"view:one", "start", "tick"});
    f.manager.update(1);
    f.expect({"stop", "home", "destroy"});
}

void test_opening_another_app_closes_the_first() {
    Fixture f;
    f.manager.open("one");
    f.manager.update(0);
    f.context.events.clear();
    f.manager.open("two");
    f.manager.update(1);
    f.expect({"stop", "home", "destroy", "view:two", "start", "tick"});
}

void test_reopening_the_current_app_does_not_restart_it() {
    Fixture f;
    f.manager.open("one");
    f.manager.update(0);
    f.context.events.clear();
    f.manager.open("one");
    f.manager.update(1);
    f.expect({"tick"});
}

void test_restart_recreates_only_an_open_app() {
    Fixture f;
    f.manager.restart();
    f.manager.update(0);
    f.expect({});
    f.manager.open("one");
    f.manager.update(0);
    f.context.events.clear();
    f.manager.restart();
    f.manager.update(0);
    f.expect({"stop", "home", "destroy", "view:one", "start", "tick"});
}

void test_unknown_apps_are_rejected() {
    Fixture f;
    TEST_ASSERT_FALSE(f.manager.open("missing"));
    TEST_ASSERT_FALSE(f.manager.open(static_cast<size_t>(3)));
    f.manager.update(0);
    f.expect({});
}

void test_failed_creation_stays_on_home() {
    Fixture f;
    f.manager.open("broken");
    f.manager.update(0);
    f.expect({});
    TEST_ASSERT_NULL(f.manager.current());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_open_is_deferred_until_update);
    RUN_TEST(test_close_removes_view_before_destroying_app);
    RUN_TEST(test_app_can_close_itself);
    RUN_TEST(test_opening_another_app_closes_the_first);
    RUN_TEST(test_reopening_the_current_app_does_not_restart_it);
    RUN_TEST(test_restart_recreates_only_an_open_app);
    RUN_TEST(test_unknown_apps_are_rejected);
    RUN_TEST(test_failed_creation_stays_on_home);
    return UNITY_END();
}
