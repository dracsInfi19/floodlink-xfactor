# FloodLink: Gods Hand Gateway Dashboard and Rescue Team App

Web interface for the [Gods Hand](https://github.com/dracsInfi19/Gods-Hand) SOS mesh: a gateway dashboard that receives SOS data over USB serial, ranks incidents and assigns rescue teams, with a phone view for each team.

## Components

| File | Function |
|:---|:---|
| `index.html` | Gateway dashboard: live map, SOS priority queue, incident records, rescue-team assignment |
| `team.html` | Rescue team phone view: assigned incidents, dispatch alert, availability toggle, navigation link |
| `node3.html` | Phone-based SOS node |

## Data path

```mermaid
flowchart LR
    N["SOS nodes"] -- "ESP-NOW (LoRa emulation)" --> G["Gateway board"]
    G -- "USB serial, 115200 baud" --> D["Dashboard"]
    D <-- "MQTT over WebSocket" --> T["Team phones"]
    P["Phone node"] -- "MQTT" --> D
```

## Features

- Priority score from SOS cause, vulnerability flags, repeated presses and battery level
- Decision levels: DISPATCH (80 and above), PRIORITY (50 to 79), MONITOR (below 50)
- Assignment in priority order to the nearest available team with free capacity
- Mesh relay demonstration: block the direct link of node 2 and route through node 1
- Simulated three-cluster scenario for use without hardware

## Usage

1. Serve the folder over HTTPS or localhost, for example `python -m http.server 8000`.
2. Open `index.html` in Chrome or Edge (Web Serial is required for the gateway connection).
3. Select **Connect gateway**, or use **Rescue Teams → Demo: 3 SOS Clusters**.
4. Open `team.html` on a phone and select a team.

## Limitations

- The radio link is emulated over ESP-NOW; it is not a LoRa range or performance measurement.
- Team synchronization uses a public MQTT broker without authentication. Do not enter real personal data.
- Team distances are straight-line, not road or water routes.
