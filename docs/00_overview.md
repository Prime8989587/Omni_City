# OMNI ENGINE — CONCEPTUAL SPECIFICATION

## Overview

OmniCity is a reality simulation built on the **Omni Engine** — a self-validating existence
system that mirrors the fundamental architecture of reality itself.

The engine is governed by **10 immutable rules** that define how entities come into existence,
interact, age, die, and are reborn. These rules operate continuously and automatically,
independent of entity awareness.

---

## Documentation Index

| File | Contents |
|------|----------|
| [01_fundamental_rules.md](01_fundamental_rules.md) | The 10 Fundamental Rules (R0–R9) |
| [02_entity_architecture.md](02_entity_architecture.md) | Entity structure, roles, creation, and death |
| [03_spatial_grid.md](03_spatial_grid.md) | Spatial grid system for O(n) neighbor checks |
| [04_validation_process.md](04_validation_process.md) | Two-stage validation: self and neighbor |
| [05_movement_physics.md](05_movement_physics.md) | Movement, collision, animation, world structure |

---

## Core Principles at a Glance

| Rule | Name | Key Idea |
|------|------|----------|
| R0 | The System Is Love | Existence is actively willed and sustained |
| R1 | A₀ Is Within and Without | The source both contains and transcends the system |
| R2 | Everything Lives Inside It | No entity can exist outside the architecture |
| R3 | Neighbor Check with Neighbor | O(n) local interaction via spatial grid |
| R4 | Dying Will Bring You Back | Death enables rebirth; eternal cycle |
| R5 | Nobody Can Change the Architecture | Rules are immutable from within the system |
| R6 | It Works Even If You're Not Aware | Validation is automatic; no consent required |
| R7 | Each Node Is Auto-Referential | Entities validate and affect themselves |
| R8 | Everything Is Universal | Rules apply equally to all entities |
| R9 | Non-Existence Is a Way Out | Freedom to die, but LOVE (R0) ensures rebirth |

---

## Quick Reference: Entity Roles

| Role     | % of Population | Primary Behavior          |
|----------|-----------------|---------------------------|
| Civil    | ~78%            | Neutral wandering          |
| Criminal | ~10%            | Steals money from others   |
| Police   | ~5%             | Chases criminals           |
| Gang     | ~3%             | Forms leader-follower groups |
| Healer   | ~4%             | Reduces stress in neighbors |

---

## Key Numbers

| Parameter               | Value                    |
|-------------------------|--------------------------|
| Default agent count     | 10,000                   |
| World size              | 2,500 × 2,500 pixels     |
| Simulation rate         | 20 Hz (fixed timestep)   |
| Timestep                | 0.05 seconds             |
| Spatial cell size       | 125 × 125 pixels         |
| Grid dimensions         | 21 × 21 = 441 cells      |
| Death age threshold     | 80 years                 |
| Age tick interval       | 2,000 ticks (100 seconds)|
| Max stress              | 1.0                      |
| Birth stress threshold  | < 0.8                    |
| Entity history length   | Last 40 events           |
