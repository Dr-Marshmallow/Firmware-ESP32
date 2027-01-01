#include "AppManager.h"

#include <cstring>
#include <utility>

AppManager::AppManager(const AppDescriptor* apps, size_t count, AppContext& context, AppHost& host)
    : apps_(apps), count_(count), context_(context), host_(host) {}

AppManager::~AppManager() { stop(); }

bool AppManager::open(size_t index) {
    if (index >= count_) return false;
    requested_ = &apps_[index];
    request_ = Request::Open;
    return true;
}

bool AppManager::open(const char* id) {
    for (size_t i = 0; i < count_; ++i) {
        if (std::strcmp(apps_[i].id, id) == 0) return open(i);
    }
    return false;
}

void AppManager::close() { request_ = Request::Close; }

void AppManager::back() {
    if (app_ && !app_->onBack()) close();
}

void AppManager::restart() {
    if (app_) request_ = Request::Restart;
}

void AppManager::update(uint32_t nowMs) {
    // Azzerata prima di eseguirla: onStart() e onStop() possono fare nuove richieste.
    const Request request = std::exchange(request_, Request::None);
    if (request == Request::Close) {
        stop();
    } else if (request == Request::Restart && app_) {
        const AppDescriptor& same = *current_;
        if (app_->survivesRestart()) {
            app_->onStop();
            host_.closeAppView();
            app_->onStart(host_.openAppView(same));
        } else {
            stop();
            start(same);
        }
    } else if (request == Request::Open && requested_ != current_) {
        const AppDescriptor& next = *requested_;
        stop();
        start(next);
    }

    if (app_) app_->onTick(nowMs);
}

void AppManager::start(const AppDescriptor& app) {
    std::unique_ptr<App> instance = app.create(context_);
    if (!instance) return;

    app_ = std::move(instance);
    current_ = &app;
    app_->onStart(host_.openAppView(app));
}

void AppManager::stop() {
    if (!app_) return;
    app_->onStop();
    // Prima la vista, poi l'app: gli eventi di eliminazione possono ancora usare l'app.
    host_.closeAppView();
    app_.reset();
    current_ = nullptr;
}
