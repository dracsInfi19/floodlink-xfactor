# Triage and assignment

## Priority score

`score = min(99, cause + 10 × flags + 5 × min(presses, 3) + battery risk)`

| Term | Points |
|:---|:---|
| Sudden fall | 50 |
| Medical | 45 |
| Trapped | 40 |
| Supplies | 20 |
| Each vulnerability flag | 10 |
| Each press or update (maximum 3) | 5 |
| Battery below 15 % | 10 |
| Battery 15 % to 29 % | 5 |

| Score | Decision |
|:---|:---|
| 80 to 99 | DISPATCH |
| 50 to 79 | PRIORITY |
| Below 50 | MONITOR |

The current node sketches set no vulnerability flags and report 100 % battery, so hardware SOS alerts score below the DISPATCH level. The `fall` cause is defined in the dashboard but is not yet sent by the firmware.

## Example (simulated scenario)

| Cluster | Calculation | Score |
|:---|:---|:---|
| Medical, elderly and injured, battery 14 % | 45 + 20 + 10 + 10 | 85 |
| Trapped, child, battery 45 % | 40 + 10 + 10 + 0 | 60 |
| Supplies, battery 82 % | 20 + 0 + 10 + 0 | 30 |

## Team assignment

1. Sort active incidents by score, highest first.
2. For each incident, select the nearest available team with free capacity (Haversine distance).
3. Reduce that team's capacity by one.
4. Mark the incident unassigned if no team qualifies.

Assignments are recalculated when an incident or team changes. The method is greedy and does not guarantee the minimum total distance.
