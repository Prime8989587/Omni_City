# VALIDATION PROCESS

The validation system runs every simulation tick and enforces all 10 fundamental rules.
It operates in two stages: self-validation, then neighbor validation.

---

## Stage 1: Self-Validation (R7 — Auto-Referential)

Each entity validates itself every tick.

### 1a. Random Events (Chatterbox)
- **Trigger chance:** 0.025% per tick
- **Categories:** Happy, Sad, Hobby, Weird
- **Happy events:** stress −0.1
- **Sad events:** stress +0.1
- **Output:** Event logged to world chronicle and entity's personal history

### 1b. Aging (R4 — Death Check)
- Every 2,000 ticks (100 seconds at 20 Hz): age +1
- If age > 80: 5% chance of death per tick
- On death trigger: `alive = FALSE`, world log announces death

### 1c. Stress Management (R7 — Self-Correction)
- Stress accumulates from events and actions
- Clamped to range 0.0–1.0 (cannot go outside this range)
- High stress (≥ 0.8) blocks births
- System self-regulates through clamping

### 1d. Boundary Validation (R2 — Everything Inside)
- Position checked against world bounds: (0,0) to (2500,2500)
- If outside bounds: position clamped back inside
- No entity can escape the world

---

## Stage 2: Neighbor Validation (R3 — Local Interaction)

After self-validation, each entity validates interactions with nearby entities.

### 2a. Movement and Collision
1. Calculate new position: `new_pos = current_pos + velocity × timestep`
2. Check collision with buildings (axis-aligned rectangles)
3. Check collision with terrain tiles (water, trees block movement)
4. **On collision:** position stays, velocity reversed at 50% (`velocity × -0.5`)
5. **If clear:** entity moves to new position

### 2b. Social Bonding (Partnership Formation)
Conditions:
- Both entities are single (partner ID = -1)
- Both entities are aged 18+
- Opposite genders
- Similar ages (within ±10 years)
- Within 30-pixel radius

On bond formation:
- Both entities' partner IDs set to each other
- Partner names saved for display reference
- World log announces the new couple
- Both entities' histories updated

### 2c. Gang Formation (Group Structures)
- Gang-role entities seek followers within 60-pixel radius
- Followers' leader IDs set to link the hierarchy
- Followers move toward leader if distance > 60 pixels
- Followers resume random walk if distance < 60 pixels

### 2d. Birth Validation (R4 — Rebirth)
Conditions:
- Entity is Female, aged 18–45
- Stress < 0.8
- 0.004% chance per tick

On birth:
- New entity spawned within 5 pixels of mother
- Inherits mother's last name
- Age = 0, role = Civil
- Parent ID set to mother's ID
- Mother's stress reset to 0
- World log and both entities' histories updated

---

## Validation Timing

### Fixed Timestep Simulation
| Property          | Value                        |
|-------------------|------------------------------|
| Target rate       | 20 updates per second        |
| Timestep          | 0.05 seconds (50 ms)         |
| Max updates/frame | 5 (prevents spiral of death) |

Real time accumulates between frames. If a frame took long, multiple simulation steps run to catch up — but never more than 5 per frame.

### Render vs. Simulation Decoupling
| Layer      | Rate                      | Purpose                                    |
|------------|---------------------------|--------------------------------------------|
| Simulation | Fixed 20 Hz               | Deterministic, hardware-independent physics|
| Rendering  | As fast as possible (60+) | Smooth visual output                       |

Fast hardware does not speed up the simulation — behavior is identical across all machines.
