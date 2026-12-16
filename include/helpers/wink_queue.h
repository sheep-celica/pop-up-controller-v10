#pragma once

#include "config.h"

// Each side counts identical pending cycles. A BOTH request can reuse a
// full side's existing slot while adding the corresponding opposite wink.
class WinkQueue {
public:
    bool enqueue()
    {
        if (pending_ >= config::pop_up::MAX_QUEUED_WINKS) return false;
        ++pending_;
        return true;
    }

    bool take()
    {
        if (!pending_) return false;
        --pending_;
        return true;
    }

    uint8_t pending() const { return pending_; }
    void clear() { pending_ = 0; }

private:
    uint8_t pending_ = 0;
};
