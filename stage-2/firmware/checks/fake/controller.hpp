#pragma once

// Laptop tests only. A simulated CAN controller and clock behind the small
// driver interface in fake/driver/twai.h. Each test file includes this once.
#include <cassert>
#include <cstdint>

#include "Arduino.h"
#include "driver/twai.h"

// One result that twai_receive() will return.
struct Event {
    uint32_t at_ms;         // when it is ready, counted from controller start
    uint32_t late_ms;       // extra delay before the call returns
    esp_err_t result;
    twai_message_t msg;
};

enum class State { uninstalled, stopped, running };

struct Fake {
    uint32_t now;           // the simulated millis()
    uint32_t started_at;
    State state;
    Event events[256];
    unsigned event_count, next_event;

    // Results to inject. ESP_OK means the call behaves normally.
    esp_err_t install_result, start_result, stop_result, uninstall_result;
    bool bus_off;           // stop is refused, but uninstall is allowed
    uint32_t pause_ms;      // once: task paused after the first post-wait check

    // What the production code did.
    unsigned installs, starts, stops, uninstalls, receives;     // calls
    uint32_t last_wait, longest_wait;
    twai_general_config_t general;
    twai_timing_config_t timing;
    twai_filter_config_t filter;
};
static Fake fake;

unsigned long millis()
{
    const uint32_t now = fake.now;

    if (fake.receives > 0) {            // the caller sees the pause next time
        fake.now += fake.pause_ms;
        fake.pause_ms = 0;
    }
    return now;
}

// Installing and starting take time, which must not use up the 30 seconds.
esp_err_t twai_driver_install(const twai_general_config_t *general,
                              const twai_timing_config_t *timing,
                              const twai_filter_config_t *filter)
{
    ++fake.installs;
    fake.now += 700;
    fake.general = *general;
    fake.timing = *timing;
    fake.filter = *filter;
    if (fake.install_result != ESP_OK)
        return fake.install_result;
    if (fake.state != State::uninstalled)
        return ESP_ERR_INVALID_STATE;
    fake.state = State::stopped;
    return ESP_OK;
}

esp_err_t twai_start()
{
    ++fake.starts;
    fake.now += 300;
    if (fake.start_result != ESP_OK)
        return fake.start_result;
    if (fake.state != State::stopped)
        return ESP_ERR_INVALID_STATE;
    fake.state = State::running;
    fake.started_at = fake.now;
    return ESP_OK;
}

esp_err_t twai_stop()
{
    ++fake.stops;
    if (fake.stop_result != ESP_OK)
        return fake.stop_result;        // stays running
    if (fake.state != State::running || fake.bus_off)
        return ESP_ERR_INVALID_STATE;
    fake.state = State::stopped;
    return ESP_OK;
}

// Like the real driver, refuses to uninstall while still running.
esp_err_t twai_driver_uninstall()
{
    ++fake.uninstalls;
    if (fake.uninstall_result != ESP_OK)
        return fake.uninstall_result;   // stays installed
    if (fake.state != State::stopped && !fake.bus_off)
        return ESP_ERR_INVALID_STATE;
    fake.state = State::uninstalled;
    return ESP_OK;
}

// Return the next event if it is ready within the wait, otherwise time out.
esp_err_t twai_receive(twai_message_t *msg, TickType_t ticks)
{
    assert(fake.state == State::running);
    assert(ticks >= 1 && ticks <= 100);
    ++fake.receives;
    fake.last_wait = ticks;
    if (ticks > fake.longest_wait)
        fake.longest_wait = ticks;

    const uint32_t elapsed = fake.now - fake.started_at;
    if (fake.next_event == fake.event_count ||
        fake.events[fake.next_event].at_ms > elapsed + ticks) {
        fake.now += ticks;
        return ESP_ERR_TIMEOUT;
    }
    const Event &event = fake.events[fake.next_event++];
    if (event.at_ms > elapsed)
        fake.now += event.at_ms - elapsed;
    fake.now += event.late_ms;
    *msg = event.msg;                   // filled even on an error result
    return event.result;
}
