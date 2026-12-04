#pragma once

#include <cstdint>

class PortalServer
{
public:
    bool start(const char* hostname);
    void stop();
    void process();
    void update_snapshot();
    bool running() const;

private:
    bool running_ = false;
};
