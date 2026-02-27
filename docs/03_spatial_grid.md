# SPATIAL GRID SYSTEM (R3 Implementation)

## Purpose

The spatial grid divides the world into cells to optimize neighbor checking.
Without it, every entity would need to check every other entity — O(n²) complexity.
With it, each entity only checks nearby cells — O(n) complexity.

---

## Grid Structure

| Property         | Value                            |
|------------------|----------------------------------|
| World dimensions | 2500 × 2500 pixels               |
| Cell size        | 125 × 125 pixels                 |
| Grid columns     | 21                               |
| Grid rows        | 21                               |
| Total cells      | 441 (21 × 21)                    |
| Cell contents    | List of entity IDs in that cell  |

---

## How the Grid Works

### Grid Population (Every Frame)
1. Clear all cells
2. For each living entity:
   - Calculate which cell it occupies: `cell_x = X ÷ 125`, `cell_y = Y ÷ 125`
   - Add entity's ID to that cell's list
3. Every cell now knows which entities are inside it

### Neighbor Validation (During Simulation)
1. Entity determines its current cell from its position
2. Checks the 3×3 grid of cells centered on its own cell (9 cells total)
3. Only validates entities found in those 9 cells
4. Ignores all entities in the remaining 432 cells

**Example:** Entity in cell (10, 10) checks cells:
```
(9,9)  (9,10)  (9,11)
(10,9) (10,10) (10,11)
(11,9) (11,10) (11,11)
```

---

## Scaling Performance

| Entity Count | Entities per cell | Checks per entity | vs Brute-force |
|--------------|-------------------|-------------------|----------------|
| 1,000        | ~5                | ~45               | 95.5% fewer    |
| 10,000       | ~23               | ~207              | 97.9% fewer    |
| 100,000      | ~226              | ~2,034            | 98.0% fewer    |
| 1,000,000    | ~2,267            | ~20,403           | 98.0% fewer    |

Complexity remains linear (O(n)) regardless of total entity count.
