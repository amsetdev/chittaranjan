# Alert Topic (`alerts/tank_{id}`) Integration Plan

## Current State
- `mqtt.c`: Already subscribes to `alerts/tank_1` through `alerts/tank_10` on MQTT connect
- `slave.c`: `update_alert_from_binary()` function already written — parses 26-byte binary payload (8-byte header + 9 x uint16) into REG_1 + 8 alarm status registers
- `slave.c`: `topic_to_tank_index()` only recognizes `telemetry/tank_N` prefix — returns -1 for `alerts/tank_N`
- `slave.c`: `mqtt_data_received()` only routes to telemetry parsers (JSON / binary)

## Problem
When an `alerts/tank_1` message arrives, `topic_to_tank_index()` returns -1 (unknown topic), so the payload is silently dropped.

## Changes Required

### 1. Update `topic_to_tank_index()` in `slave.c`
Refactor to return both the tank index **and** the topic type (telemetry vs alert).

Add an enum:
```c
typedef enum { TOPIC_UNKNOWN, TOPIC_TELEMETRY, TOPIC_ALERT } topic_type_t;
```

Replace `topic_to_tank_index()` with a new function:
```c
static topic_type_t parse_topic(const char *topic, int topic_len, int *tank_idx)
```
- Try `telemetry/tank_` prefix first → return `TOPIC_TELEMETRY`
- Try `alerts/tank_` prefix next → return `TOPIC_ALERT`
- Neither → return `TOPIC_UNKNOWN`

### 2. Update `mqtt_data_received()` in `slave.c`
- Call `parse_topic()` instead of `topic_to_tank_index()`
- If `TOPIC_TELEMETRY`: existing flow (JSON or binary → `update_tank_registers` / `update_tank_from_binary`)
- If `TOPIC_ALERT`: call `update_alert_from_binary(tank_idx, data, data_len)`
- If `TOPIC_UNKNOWN`: log warning and return
- Telemetry updates `tank_last_rx[]` and clears heartbeat bit — alerts do NOT (alerts are separate events, not periodic telemetry)

### 3. No changes to `mqtt.c`
Subscriptions already in place.

### 4. No changes to `slave.h`
No new struct fields needed.
