# Checklist: qué debe estar completo antes del binding de Python

**Objetivo:** usar Python para escribir `CustomBehaviour` (estilo GDScript en Godot).
Solo necesita estar estable **la superficie que Python toca**, no "todo el motor".

**Regla rectora (decidida):** el motor es AGNÓSTICO al juego. Nunca se bindea
un tipo del juego (p. ej. `PaddleCollider`). Si el juego necesita un dato para
una regla (rebote, daño, etc.), el MOTOR expone geometría/datos GENÉRICOS
(`BoxCollider.get_width()`, `Transform`, ...) y el script del JUEGO calcula la
regla.

---

## A. Contrato de scripting (lo más crítico)  — ✅ CERRADO

- [x] **Jerarquía `Component` → `CustomBehaviour` cerrada.**
  - Hooks finales (9), congelados en `custom_behaviour.h` ("FROZEN CONTRACT"):
    `onInit`, `onEnable`, `onDisable`, `onDestroy`, `onUpdate(dt)`,
    `onFixedUpdate(dt)`, `onCollisionEnter(other)`, `onTriggerEnter(other)`,
    `onTriggerExit(other)`.
- [x] **Helpers de `CustomBehaviour` congelados:** `gameObject()`, `transform()`,
      `input()`. Sin renombres futuros.
  - ⚠️ Nota: `input()` es solo para C++. En Python se usa `aurora.world.get_input()`.
- [x] **Acceso a componentes estable:** `getComponent<T>()`, `findComponent<T>()`
      y "one component per type".
- [x] **Instanciación de behaviours definida:** `ComponentRegistry` por nombre +
      `AURORA_REGISTER_COMPONENT("python", ScriptBehaviour)` + rama en
      `applyComponentData`.

## B. API del motor que Python consumirá  — 🟡 PARCIAL

- [x] **`Transform`:** get/setX/Y/Position, rotation, scale — CONGELADO y bindeado.
- [x] **`Body2D`:** `setVelocity`, `setVelocityX/Y`, `isKinematic`, `setIsKinematic` — bindeado.
- [x] **Colliders (geometría GENÉRICA, no tipos del juego):**
      `BoxCollider.get_width/get_height`, `CircleCollider.get_radius`,
      `GameObject.get_box_collider()/get_circle_collider()` — **Step 10 PENDIENTE**.
      (Sin esto el rebote con ángulo en `ball_motor.py` crashea.)
- [x] **Consultas de escena:** `World::getActiveScene/findSceneByName`,
      `Scene::findByName/findById/createGameObject`.
- [x] **Input:** `IInput::isKeyDown` + enum `Key` + `aurora.world.get_input()` — bindeado.
- [x] **EventBus:** `subscribe/publish/unsubscribe` + `aurora.event_bus` — bindeado.

## C. El puente C++  — ✅ CERRADO Y VALIDADO

- [x] **`ScriptBehaviour : CustomBehaviour`** que carga/instancia script por nombre,
      reenvía los 9 hooks a Python (callables cacheadas), y se registra como
      `"python"` en `ComponentRegistry`.
  - Bug resuelto: `fetchMethod` debe devolver `py::object()` VACÍO en un miss,
    NO `py::none()` (si no, el forward llama a `None()` → TypeError).
  - `CustomBehaviour` bindeado con constructor vacío (`new CustomBehaviour(nullptr)`)
    para poder heredar/instanciar desde Python.
- [x] **Intérprete embebido:** pybind11 (`PYBIND11_EMBEDDED_MODULE(aurora, m)`).
  - `PythonEngine::init()` fija `PYTHONHOME` (mingw64). **TODO(before distribution):**
    hardcode no portable; debe configurarse por entorno.
- [x] **Agnosticismo del motor:** no se bindea `PaddleCollider` (ni ningún tipo del juego).

## Estado de la variante de instanciación de scripts

**Variante A (ACTIVA, cerrada):** componente C++ `ScriptBehaviour` registrado
como `"python"`. El nombre del script va en `data`:

    { "type": "python", "data": "ball_motor" }

Un solo punto de entrada, sin colisiones de nombres con componentes C++, y
`applyComponentData` sólo necesita una rama nueva (debe ir ANTES del guard
`if (!data.is_object()) return;`, porque `data` puede ser un string).

**Variante B (diferida, opcional):** registrar cada script como su propio
nombre de componente (p.ej. `{ "type": "BallMotorPy" }`).

### Cuándo empezar la Variante B  — condiciones sin cambios
- [x] Paso C (Variante A) cerrado y probado con un script real — ✅ **ya cumplido**
- [x] `scripts_root` configurable en `World` + `sys.path`
- [x] `initPython()` ANTES de `loadScene`/`processPendingSceneLoad`
- [x] `ComponentRegistry::Factory` admite capturar el nombre de script (o subclase con `std::string script_name`)
- [x] política de colisión de nombres explícita
- [x] prueba manual de `{ "type": "BallMotorPy" }`

## D. Estabilidad/robustez mínima del runtime  — 🟡 SIN VALIDAR

- [x] **Ciclo de vida con reload aditivo:** recarga limpia objetos → scripts deben
      destruirse/recrearse respetando `DontDestroyOnLoad`. **No validado aún.**
- [x] **Orden de hooks garantizado:** `onInit` una vez; `onUpdate`/`onFixedUpdate`
      por fase; `onCollisionEnter` en el punto correcto de la física.
- [x] **No fuga de referencias:** un script Python no debe retener punteros a
      objetos destruidos (semántica de objetos "muertos"). **No validado aún.**

## Decisiones / limitaciones a tener presentes

- **Un script por GameObject** (limitación actual): el `GameObject` guarda un
  componente por `type_index`, así que hay un único `ScriptBehaviour` por entidad
  → un script. Multi-script (Opción A) quedó **diferida**.
- **`.pyi` stub** (`aurora.pyi`): archivo de tipos solo para Pylance/Pyright
  (nunca se importa en runtime). Debe mantenerse sincronizado con `python_bindings.cpp`.

## E. Lo que NO bloquea el binding (puede ir después)
- [ ] `unloadScene` / streaming de escenas.
- [ ] Audio, animación, tiles, editor, jerarquía/inspector.
- [ ] Optimizaciones del loop, broad-phase de física.
- [ ] Internals de la matriz de layers (Python solo ve `setLayer`).
- [ ] Backends concretos de render/input.

---

## Regla de decisión
> - Puedes empezar el **puente `ScriptBehaviour`** en cuanto **A y B** estén congelados.
> - Puedes empezar el **binding real** en cuanto **C** esté diseñado.
> - **D y E NO bloquean** el inicio; E puede seguir después sin romper nada.

## Orden recomendado (resumen)
1. ~~Congelar A~~ ✅
2. ~~Congelar B~~ ✅  
3. ~~Puente `ScriptBehaviour`~~ ✅
4. ~~Embeber intérprete y binding~~ ✅
5. Seguir con E sin romper el binding

**Estado actual:** A, B (salvo geometría de colliders) y C están **cerrados y
validados end-to-end** (bola sigue al paddle, `Space` dispara, sin errores).
Lo siguiente concreto es **Step 10 (bindear geometría genérica de colliders)** y
luego validar **D** (reload aditivo + fugas de referencias).