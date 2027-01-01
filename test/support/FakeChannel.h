#pragma once

#include <deque>
#include <string>

#include "PcLink.h"

/// Canale simulato: il test scrive in `receive` e legge ciò che è stato inviato in `sent`.
class FakeChannel : public ByteChannel {
public:
    int read() override {
        if (input_.empty()) return -1;
        const unsigned char byte = static_cast<unsigned char>(input_.front());
        input_.pop_front();
        return byte;
    }

    bool write(const char* data, size_t length) override {
        if (full) return false;
        sent.append(data, length);
        return true;
    }

    void receive(const std::string& text) { input_.insert(input_.end(), text.begin(), text.end()); }

    /// Ci sono dati ricevuti e non ancora letti.
    bool pending() const { return !input_.empty(); }

    std::string sent;
    bool full = false;  ///< Il PC non legge: non si può inviare nulla.

private:
    std::deque<char> input_;
};
