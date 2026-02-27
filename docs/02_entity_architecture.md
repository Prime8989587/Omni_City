# ENTITY ARCHITECTURE

## What is an Entity (Node/Agent)?

**Definition:**
- Individual unit of existence in the system
- Either exists (valid) or doesn't exist (invalid)
- No partial states - binary existence only

---

## Core Properties

Every entity has the following properties:

### 1. Identity
| Property   | Description                                      |
|------------|--------------------------------------------------|
| ID         | Unique numeric identifier                        |
| First name | Gender-appropriate Romanian name                 |
| Last name  | Family name; inherited from parent if born       |
| Gender     | Male or Female                                   |
| Age        | 0 for babies; 18–55 for adults at spawn          |

### 2. Existence State
| Property | Values         | Behavior                                         |
|----------|----------------|--------------------------------------------------|
| Alive    | TRUE or FALSE  | If FALSE: entity ceases immediately, removed from all processing |

Binary only — no partial states.

### 3. Spatial Properties (R3 — Neighbor Validation)
| Property        | Description                              |
|-----------------|------------------------------------------|
| X position      | 0 to 2500 pixels (horizontal)            |
| Y position      | 0 to 2500 pixels (vertical)              |
| X velocity      | Speed left/right                         |
| Y velocity      | Speed up/down                            |
| Animation timer | Which frame of walk cycle                |

### 4. Self-Validation State (R7 — Auto-Referential)
| Property | Range / Values                          | Description                  |
|----------|-----------------------------------------|------------------------------|
| Stress   | 0.0 to 1.0                              | Internal coherence metric    |
| Money    | Numeric amount                          | Resource validation          |
| Role     | Civil, Criminal, Police, Gang, Healer   | Behavioral archetype         |

### 5. Relationship Bonds (R3 — Neighbor Connections)
| Property     | Description                                       |
|--------------|---------------------------------------------------|
| Partner ID   | Romantic link; -1 if single                       |
| Parent ID    | Creator entity; -1 if original spawn              |
| Leader ID    | Gang leader link; -1 if independent               |
| Partner name | Saved name for display                            |

### 6. History (R1 — Within and Without)
- Stores last 40 life events
- Carries its own past
- Example events: born, found partner, had child, random life event

---

## Entity Roles

| Role       | Population | Behavior                           | Visual                   |
|------------|------------|------------------------------------|--------------------------|
| Civil      | ~78%       | Default; neutral movement          | Blue-tinted clothing     |
| Criminal   | ~10%       | Steals money from others           | Red-tinted / dark outfit |
| Police     | ~5%        | Chases criminals                   | Blue uniform             |
| Gang       | ~3%        | Forms groups with leaders          | Purple-tinted clothing   |
| Healer     | ~4%        | Reduces stress in nearby entities  | White/light clothing     |

> Player character starts as Police role.

---

## Entity Creation

### Initial Spawn (Game Start)
1. System generates `NUM_AGENTS` entities (default: 10,000)
2. Each assigned a random Romanian name
3. Gender determined randomly (50/50 split)
4. Age randomized between 18–55 years
5. Spawned at a random valid position (not inside buildings)
6. Given random velocity for movement
7. Role assigned based on distribution percentages above

### Birth During Simulation (R4 — Rebirth)
Conditions required for birth:
- Entity is Female
- Age is between 18–45
- Stress is below 0.8
- Random chance triggers (~0.004% per tick)

Birth process:
1. New baby entity created near mother (within 5 pixels)
2. Baby inherits mother's last name
3. Baby's gender randomized
4. Baby's age starts at 0
5. Baby assigned Civil role
6. Baby's parent ID set to mother's ID
7. Mother's stress resets to 0
8. World log announces birth
9. Both mother and baby gain history entries

---

## Entity Death (R4 — Death)

### Age-Based Death
- Threshold: age 80
- Each tick after age 80: 5% chance of death
- On death: `alive` flag set to FALSE
- Entity immediately ceases validation
- World log announces death with name and age

### Consequence of Death
| State change | Effect |
|---|---|
| Removed from spatial grid | Not processed by neighbors |
| Not rendered | Invisible |
| Not validated | No CPU cost |
| Cleaned from memory | Eventually deallocated |
