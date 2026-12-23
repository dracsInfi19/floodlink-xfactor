# Implementation status

| Capability | Status |
|:---|:---|
| Button SOS with cancel window | Implemented |
| Fall detection | Implemented; thresholds not validated |
| Person profile over radio | Implemented |
| Gateway serial output and live dashboard | Implemented |
| Priority scoring and team assignment | Implemented |
| Team phone view and phone SOS node | Implemented |
| GPS position | Implemented in node 2 |
| Multi-hop relay | Dashboard display only; firmware not included |
| Distinct fall cause over radio | Not implemented |
| Battery measurement | Not implemented |
| LoRa SX1278 radio | Planned |
| Heartbeat, rerouting, store-and-forward | Planned |
| Drone relay and computer vision | Planned |
| Encryption and authenticated broker | Planned |

## Next steps

1. Add relay firmware with duplicate suppression.
2. Send `fall` as a separate cause (node and gateway).
3. Replace ESP-NOW with SX1278 LoRa and measure range and delivery ratio.
4. Escape all MQTT-supplied fields in the dashboard and move to an authenticated broker.
5. Measure fall-detection false positives and misses.
