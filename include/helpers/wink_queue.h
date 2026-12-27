#pragma once

#include "config.h"

struct WinkQueueSettings {
    bool enabled = config::pop_up::DEFAULT_WINK_QUEUE_ENABLED;
    uint8_t maximum = config::pop_up::DEFAULT_QUEUED_WINKS;

    // One NVS write keeps the toggle and the saved limit together.
    uint8_t encode() const { return maximum | (enabled ? 0x80 : 0); }

    static WinkQueueSettings decode(uint8_t stored)
    {
        WinkQueueSettings settings;
        if ((stored & 0x7f) <= config::pop_up::MAX_QUEUED_WINKS) {
            settings.enabled = (stored & 0x80) != 0;
            settings.maximum = stored & 0x7f;
        }
        return settings;
    }
};

// Each side counts identical pending cycles. A BOTH request can reuse a
// full side's existing slot while adding the corresponding opposite wink.
class WinkQueue {
public:
    void configure(WinkQueueSettings settings)
    {
        limit_ = settings.enabled ? settings.maximum : 0;
        if (pending_ > limit_) pending_ = limit_;
    }

    bool enqueue()
    {
        if (pending_ >= limit_) return false;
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
    uint8_t limit_ = config::pop_up::DEFAULT_QUEUED_WINKS;
    uint8_t pending_ = 0;
};
