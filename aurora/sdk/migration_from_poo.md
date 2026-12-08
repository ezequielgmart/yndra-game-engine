# Migration Progress — Brick Breakers → Game Object + Component

> Estado actual de la migración. Los pasos 1-3 (infraestructura base) están **escritos y compilan**, pero **no se han ejecutado**. Compilar no es lo mismo que funcionar.

---

## Estado real de los pasos

### ✅ Paso 1 — Infra (`Component`, `GameObject`, `Transform`, `Scene`)

- **Escrito:** sí (los 4 tipos + sus `.cpp`).
- **Compila:** sí.
- **Test de comportamiento:** ❌ pendiente (el `test_infra.cpp` nunca se corrió).

### ✅ Paso 2 — EventBus (desacoplado, tipo Unity, sin cola)

- **Escrito:** sí (`event_bus.h` + `event_bus.cpp`).
- **Compila:** sí (`-fsyntax-only` pasó).
- **Test de comportamiento:** ❌ pendiente (`test_event_bus.cpp` nunca se corrió). El `world.h/cpp` legacy sigue en pie (correcto, se migra en pasos 4-7).

### ✅ Paso 3 — Colliders como componentes

- **Escrito:** sí (`collider.h`, `box_collider.*`, `circle_collider.*`).
- **Compila:** sí (tras los fixes de `<algorithm>` y `protected`).
- **Test de comportamiento:** ❌ pendiente (decisión: sin tests por ahora).

> **Deuda clave:** los tres pasos compilan pero ninguno se ha ejecutado. **Compilar ≠ funcionar.** Los templates del bus no se instancian hasta que se usan; los `overlaps` no se calculan hasta que se llaman. Hasta que no corra algo, no se sabe si hay bugs lógicos (signo en el AABB, orden en el check de círculos, etc.).

---

## Lo que falta del plan (de §9)

### Paso 4 — Migrar `Brick` (primera entidad real)

- `Brick` deja de ser clase → `Transform` + `SpriteRenderer` + `BoxCollider` + `Health`.
- **Necesitas crear** (no existen aún): `Health` (componente), `SpriteRenderer` (componente de render).
- La lógica de muerte (`health <= 0 → destruir`) requiere decidir dónde vive: en un handler de evento (`BrickHitEvent`) o en el primer `CollisionSystem`.
- Valida el patrón con la entidad más simple (cero dependencias de otras entidades).

### Paso 5 — `Ball` (la más cara)

- Mover los rebotes (`ballRebounding`, `ballHitPaddleHandler`, `ballHitBrickHandler`) a eventos/sistema.
- `Ball` deja de conocer `Player` y `Brick` (eliminar `dynamic_cast`, quitar `player.h`/`brick.h` de sus includes).
- `BallMotor` + `BallState` (attached/outOfBounds) + `CircleCollider`.

### Paso 6 — `Player`

- `PaddleMotor` + `PlayerController` + `Lives` + `BoxCollider`.
- Consume `BallLostEvent`; emite `PlayerDiedEvent`.

### Paso 7 — Sistemas

- `CollisionSystem` único (deduplicar el `checkCollisions` de `GameEngine` y `LevelBase`).
- `RenderSystem`, `InputSystem`, `LevelController` (vidas/derrota/reinicio), `ScoreSystem`.
- Migrar `LevelBase`/`Level1` a `Scene` + sistemas. Aquí se retira el legacy.
- Debug de colliders (el render que quitamos, ahora como sistema).

### Paso 8 — Limpieza

- Borrar `game_obj.h` legacy, jerarquía de herencia, `GameEngine` duplicado, `world.h` legacy, código muerto comentado.

### Paso 9 — Smoke test de regresión

- Que Brick Breakers se juega igual que antes.

### Paso 10 — `.pak` (rutas de assets portables).

---

## Resumen en tabla

| Paso | Estado | Test | Notas |
|---|---|---|---|
| 1. Infra | 🟡 Escrito y compila | ❌ | Smoke test pendiente |
| 2. EventBus | 🟡 Escrito y compila | ❌ | Event bus test pendiente; `World` legacy coexiste |
| 3. Colliders | 🟡 Escrito y compila | ❌ | Sin tests (decisión) |
| 4. Brick | ⬜ No empezado | — | Necesita `Health` + `SpriteRenderer` |
| 5. Ball | ⬜ No empezado | — | La más compleja; va después de Brick |
| 6. Player | ⬜ No empezado | — | Consume `BallLostEvent` |
| 7. Sistemas | ⬜ No empezado | — | `CollisionSystem` + migrar `LevelBase` → `Scene` |
| 8. Limpieza | ⬜ No empezado | — | Borrar legacy |
| 9. Regresión | ⬜ No empezado | — | Jugar = igual |
| 10. `.pak` | ⬜ No empezado | — | Último |

**Hecho:** infraestructura base (pasos 1-3), sin validación en runtime.
**Falta:** migrar las 3 entidades + sistemas + limpieza + test final.

---

## Recomendación antes del Paso 4

Antes de migrar `Brick`, conviene hacer dos cosas:

1. **Correr un smoke test mínimo de la infra** (15 min): crear una `Scene`, un par de `GameObject`, añadir `Transform` + `BoxCollider`, llamar `overlaps` con valores conocidos y comprobar que da bien. Es el test de los pasos 1-3 junto. Si falla, el bug está en la base; si pasa, se migra `Brick` con confianza.

2. **Decidir** dos preguntas de diseño del Paso 4:
   - ¿La muerte de `Brick` va por **evento** (`BrickHitEvent`) o por el `CollisionSystem` (que aún no existe)?
   - ¿Se crea ya `SpriteRenderer` (dibujo) o se migra `Brick` **sin** render todavía (solo lógica + collider) y el dibujo entra en el Paso 7?

**Recomendación:** test mínimo primero (ahorra depurar `Brick` con la base rota), y migrar `Brick` **sin render** al principio (valida colisión + health; el dibujo después).