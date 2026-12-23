# Protocol

## Radio packets (ESP-NOW broadcast)

Both structures are packed and end with a one-byte XOR checksum.

### SOS packet, 20 bytes, magic `0xA5`

| Field | Type | Meaning |
|:---|:---|:---|
| `magic`, `type`, `node` | 3 × u8 | `type`: 1 SOS, 2 update, 3 cancel |
| `seq` | u16 | SOS sequence number, stored in flash |
| `kind` | u8 | 0 medical, 1 trapped, 2 supplies |
| `flags` | u8 | bit 0 child, 1 injured, 2 pregnant, 3 elderly |
| `n` | u8 | Update count |
| `battery`, `msg`, `fix` | 3 × u8 | Battery %, follow-up code, position status |
| `lat_e6`, `lon_e6` | 2 × i32 | Degrees × 1,000,000 |
| `crc` | u8 | XOR checksum |

### Profile packet, 200 bytes, magic `0xA7`

Header (`magic`, `type` = 4, `node`, `age`, `sex`), then `serial[16]`, `name[24]`, `blood[6]`, `phone[20]`, `address[48]`, `notes[48]`, `contact[32]` and `crc`.

The profile is sent before the SOS. Both are repeated every 15 s while the SOS is active.

## Serial output (gateway, 115200 baud)

One JSON object per line: `gateway` (position, every 5 s), `profile`, and event records of type `sos`, `update` or `cancel`.

```json
{"id":"EV-01-0007","type":"sos","node":1,"seq":7,"kind":"medical","flags":[],"n":0,"battery":100,"msg":0,"fix":1,"lat":10.000400,"lon":76.300300,"rssi":0}
```

The `rssi` field is currently always 0.

## MQTT topics

Broker: `wss://broker.hivemq.com:8884/mqtt`. Prefix: `floodlink/xfactor_v2`.

| Topic | Direction | Content |
|:---|:---|:---|
| `/team/{id}` | Dashboard to phone (retained) | Assigned incidents |
| `/team-status` | Phone to dashboard | Availability and sync requests |
| `/node3` | Phone node to dashboard | SOS or cancel |
