<div align="center">

# FloodLink

### Offline SOS mesh and rescue dispatch for flood response

![ESP32](https://img.shields.io/badge/ESP32-Arduino-00979D?logo=espressif&logoColor=white)
![Radio](https://img.shields.io/badge/Radio-ESP--NOW%20(LoRa%20emulation)-orange)
![Dashboard](https://img.shields.io/badge/Dashboard-Web%20Serial%20%2B%20Leaflet-22d3ee)
![Sync](https://img.shields.io/badge/Sync-MQTT%20over%20WebSocket-660066)
![Event](https://img.shields.io/badge/CircuitX%202026-Grand%20Finale-34d399)

</div>

FloodLink transmits SOS alerts from wearable ESP32 nodes to a gateway without cellular coverage, ranks each incident with a transparent priority score, and assigns rescue teams. It was developed by team **Triple Helix** for the CircuitX 16-hour hackathon (IEEE CASS and IEEE PES, BMSITM, 19–20 December 2026). It extends the [Gods Hand](https://github.com/dracsInfi19/Gods-Hand) project.

## Features

| Area | Function |
|:---|:---|
| SOS trigger | 3 s button hold, or MPU-6050 free-fall and impact detection |
| False-alarm control | 10 s cancel window before transmission; cancel after transmission |
| Status updates | 1, 2 or 3 clicks: medical, trapped, food and water |
| Incident record | Person profile stored on the node and sent with the SOS |
| Triage | Score from 0 to 99 with an on-screen rule breakdown |
| Dispatch | Priority-ordered assignment to the nearest team with free capacity |
| Field view | Team phone page with alert, availability toggle and navigation link |
| Hardware-free test | Three simulated SOS clusters and a phone-based SOS node |

## Architecture

```mermaid
flowchart LR
    N1["SOS node 1<br/>ESP32"] -- "ESP-NOW" --> G["Gateway<br/>ESP32"]
    N2["SOS node 2<br/>ESP32"] -- "ESP-NOW" --> G
    G -- "USB serial, JSON" --> D["Dashboard<br/>index.html"]
    D <-- "MQTT" --> T["Team phones<br/>team.html"]
    P["Phone node<br/>node3.html"] -- "MQTT" --> D
```

## Repository layout

| Path | Content |
|:---|:---|
| `index.html` | Gateway dashboard |
| `team.html` | Rescue team phone view |
| `node3.html` | Phone-based SOS node |
| `firmware/gateway` | Gateway receiver, serial JSON output |
| `firmware/node1_sos`, `firmware/node2_sos` | SOS node sketches |
| [`docs/HARDWARE.md`](docs/HARDWARE.md) | Parts, wiring, flashing and controls |
| [`docs/PROTOCOL.md`](docs/PROTOCOL.md) | Radio packets, serial JSON and MQTT topics |
| [`docs/TRIAGE.md`](docs/TRIAGE.md) | Priority scoring and team assignment |
| [`docs/STATUS.md`](docs/STATUS.md) | Implementation status and roadmap |

## Quick start

**Without hardware**

```bash
git clone https://github.com/dracsInfi19/floodlink-xfactor.git
cd floodlink-xfactor
python -m http.server 8000
```

1. Open `http://localhost:8000` in Chrome or Edge.
2. Select **Rescue Teams → Demo: 3 SOS Clusters**.
3. Open `team.html` and select a team. An internet connection is required for map tiles and MQTT.

**With hardware**

1. Flash the gateway and node sketches (see [hardware guide](docs/HARDWARE.md)).
2. Close the Arduino Serial Monitor.
3. On the dashboard, select **Connect gateway** and choose the serial port.
4. Hold a node button for 3 s.

## Limitations

- The radio link is ESP-NOW and stands in for LoRa. No LoRa range or performance has been measured.
- The firmware in this repository does not relay packets between nodes. The **Block N2 Direct** control requires relay firmware that is not included.
- MQTT uses a public broker without authentication or encryption. Use demo data only.
- ESP-NOW traffic, including profile data, is unencrypted.
- Team distance is straight-line, not a road or water route.

This is a hackathon prototype and is not suitable for real emergency use.

## Team Triple Helix

Adarsh S Vajrawad (team lead) · Nithin Kumar S L · Samrudh Gowda S

Cambridge Institute of Technology, K.R. Puram, Bengaluru
