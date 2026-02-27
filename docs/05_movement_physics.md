# MOVEMENT AND PHYSICS (R5 — Immutable Laws)

## Movement System

### Velocity-Based Movement
- Each entity has an X velocity and Y velocity
- Position update formula: `X = X + (velocity × timestep)`
- Timestep is always 0.05 seconds (fixed physics rate)
- Natural movement emerges from velocity changes over time

### Player Movement
| Input        | Effect                            |
|--------------|-----------------------------------|
| W key        | Y velocity = −80 (move up)        |
| S key        | Y velocity = +80 (move down)      |
| A key        | X velocity = −80 (move left)      |
| D key        | X velocity = +80 (move right)     |
| SHIFT + WASD | Speed doubled to 160 (sprint)     |

### NPC Movement (Autonomous)

**Independent entities — Random Walk:**
- Small random changes to velocity each tick: −3 to +3 added to current velocity
- Speed clamped to max 35 pixels/second
- Creates natural wandering behavior

**Gang followers — Leader Pursuit:**
- If distance to leader > 60 pixels: move toward leader at speed 70
- If distance to leader < 60 pixels: resume random walk
- Creates group cohesion

---

## Collision System

### Building Collision
- Buildings are axis-aligned rectangles (X, Y, Width, Height)
- Each entity treated as a 5×5 pixel square
- Before moving, check if new position overlaps any building
- **On collision:** do not move, bounce back (`velocity × −0.5`)
- **Optimization:** skip buildings more than 300 pixels away (early-out)

### Terrain Collision
- World divided into 100×100 pixel tiles
- Tile types:

| Tile Type | Passable |
|-----------|----------|
| Grass     | Yes      |
| Road      | Yes      |
| Water     | No       |
| Tree      | No       |

- Before moving, check tile at new position
- **On blocked tile:** do not move, bounce back

### Boundary Collision (R2 — Everything Inside)
- World bounds: 0 to 2500 pixels in both X and Y
- If entity would move outside bounds: position clamped to boundary edge
- Entity can never escape the world

---

## Animation System

### Walk Cycle
- 4 animation frames per entity
- Frames stored as 16×16 pixel sprite data
- Animation timer advances based on movement speed:
  `timer += speed × 0.015`
- Frame selected by: `frame = (int)timer % 4`
- Faster movement → faster animation
- Standing still → frozen on frame 0

### Frame Sequence
| Frame | Description           |
|-------|-----------------------|
| 0     | Standing (legs together) |
| 1     | Left leg forward      |
| 2     | Standing (legs together) |
| 3     | Right leg forward     |
| —     | Loop back to Frame 0  |

### Sprite Layers (Composited in Order)
1. **Base layer** — Skin tone, shadows, eyes
2. **Hair layer** — Recolorable per entity
3. **Shirt layer** — Recolorable by role
4. **Pants layer** — Recolorable by role

All layers composited in order to produce the final sprite.

---

## World Structure

| Property         | Value               |
|------------------|---------------------|
| Total world size | 50,000 × 50,000 pixels |
| Screen viewport  | 1,280 × 720 pixels  |
| World scale      | 2.5× larger than screen |
| Camera           | Can pan to any area of the world |
