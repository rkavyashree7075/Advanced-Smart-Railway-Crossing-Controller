# Test cases

Expected behaviour, based on `sketch.ino`.

| No. | Action | Expected result |
|---|---|---|
| 1 | Start the simulation | LCD shows ROAD OPEN, TRAINS: 0; green LED on |
| 2 | Press East or West entry | TRAIN WARNING for 5 s; red LED and buzzer pulse |
| 3 | Wait 5 s | Both gates move from 0° to 90° |
| 4 | Enter two or more trains | Count increases; gates stay closed |
| 5 | Press the matching exits | Count decreases; at 0 the clearance check starts |
| 6 | Wait 3 s with no obstacle | Gates open; ROAD OPEN |
| 7 | Set distance to 15 cm or less during clearance | OBSTACLE! shown; gates stay closed |
| 8 | Set distance to 20 cm or more | Obstacle clears; 3 s wait restarts |
| 9 | Enter a train while gates are opening | Gates close again immediately |
| 10 | Press an exit with that count at 0 | SYSTEM FAULT, UNMATCHED EXIT |
| 11 | Press Emergency | SYSTEM FAULT, EMERGENCY; gates move closed |
| 12 | With no trains, obstacle or emergency held, press Reset | Fault clears; gates reopen after clearance |
