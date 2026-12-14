#pragma once

#include <string>
#include <memory>
#include <unordered_map>
#include <typeindex>
#include <utility>   // std::forward, std::move

namespace aurora {

// Forward declaration only. The full definition lives in "component.h".
// We can hold/wire pointers to an incomplete type here, but we CANNOT destroy
// it from this header, which is why the destructor is defined in the .cpp.
class Component;
class IInput; // For declaration only, we just sotre a pointer, so the full def is not needed in this header. 

/*
  GameObject
  ----------
  An entity in the game-object + component architecture.
 
  It is a plain container: it owns a set of components and nothing else. It holds
  NO game logic. Behavior and appearance come entirely from the components attached
  to it. Every GameObject gets its identity (id + name) from the owner that creates
  it (the Scene), never from itself.
 
  Component storage model: ONE COMPONENT PER TYPE.
    - The key is `std::type_index(typeid(T))`, so a given component type can appear
      at most once per GameObject. This is enforced structurally by the map itself.
    - Lookups are O(1) (hash), no dynamic_cast needed: the key already guarantees
      the concrete type stored under it.
    - Custom components of DIFFERENT types can coexist freely; only duplicates of
      the SAME type are impossible by design.
 */
class GameObject {
public:
    GameObject(int id, std::string name);
    ~GameObject();

    // No copy: a GameObject uniquely owns its components.
    GameObject(const GameObject&) = delete;
    GameObject& operator=(const GameObject&) = delete;

    // Movable: allow transferring ownership of the whole entity.
    GameObject(GameObject&&) noexcept = default;
    GameObject& operator=(GameObject&&) noexcept = default;

    // --- Getters (const: they don't mutate the object) ---
    int getId() const;

    // Returned by const-reference to avoid copying the string on every call.
    // Do not store this reference beyond the GameObject's lifetime.
    const std::string& getName() const;

    //  injection point. Scene calls this right after creating the object
    // so every component can later read input without the engine knowing
    // which concrete behaviour needs it.
    void setInput(IInput* input) { input_ = input; }

    /* read access. Returns nullptr if no input was injected (e.g. an
     object built manually outside a Scene), so callers must null-check. */
    IInput* getInput() const { return input_; }
    
        
    void fixedUpdate(float fixedDt);


    // Advances every component by one frame. GameObject owns the component map,
    // so it is the only place that can iterate it (one pass, no lookups).
    void update(float dt);



    /*
      addComponent<T>(args...)
      ------------------------
      the GameObject creates the component internally.
     
      The caller never allocates or passes an instance. It only states the concrete
      TYPE `T` (in the angle brackets) and the constructor arguments for it, then
      this method builds it and takes ownership.
     
        ball.addComponent<BallMotor>(5.0f);   // GameObject does `new BallMotor(5.0f)`
     
      template <typename T>         -> `T` is the concrete component type (e.g. BallMotor)
      template <typename... Args>   -> any number of constructor args, generically typed
      Args&&... args                -> perfect-forwarding references (no extra copies)
     
      Returns a raw, NON-OWNING pointer to the component so the caller can configure
      it right after creation. Ownership stays inside the GameObject (via unique_ptr).
     
      NOTE: this method is a template, so its body MUST live in the header. The
      compiler cannot generate the code for each concrete `T` otherwise.
     */
    template <typename T, typename... Args>
    T* addComponent(Args&&... args) {
        // 1) Build the concrete component and wrap it in a unique_ptr right away.
        //    std::forward keeps the argument value categories intact (avoids copies).
        /*note: <this> inside addComponent is the owning GameObject*. That way, the component is created already knowing who owns it, without the caller having to pass it in. */
        auto component = std::make_unique<T>(this, std::forward<Args>(args)...);


        // 2) Grab a raw observer pointer BEFORE moving ownership away.
        //    After std::move, the local `component` becomes null, so it must be
        //    taken now. `component` is a unique_ptr<T>, so `get()` yields T*.
        T* raw = component.get();

        // 3) Store it upcast to the base type: unique_ptr<T> converts implicitly
        //    to unique_ptr<Component> because T derives from Component.
        //    std::move transfers the sole ownership into the map (unique_ptr is
        //    move-only). The key is the concrete type T, guaranteeing one per type.
        components[std::type_index(typeid(T))] = std::move(component);

        /* 
          4) Lifecycle: the component is fully constructed and owned now. Call
          onInit() exactly once here (Unity-like "Awake"). Doing it AFTER
          storage means that, if onInit() looks up sibling components via getComponent<>, they are already present in the map.
        */
        raw->onInit();
        raw->onEnable();

        // 5) Hand the pointer back so the caller can read/write the component.
        return raw;
    }

       /*
      addComponent(const std::string& name)
      -------------------------------------
      Runtime version of addComponent<T>(): looks the component up in the global
      ComponentRegistry by name and adopts it. This is what lets game code (or a
      future JSON loader) create components without the concrete type being
      visible in the caller's translation unit.

      Semantics match the template overload:
        - ONE component per type: if a component of the same type already exists,
          it is replaced.
        - onInit() is called exactly once, after storage.

      Returns a raw NON-OWNING pointer (the GameObject owns it), or nullptr if
      `name` is not registered. Defined in the .cpp because it needs the full
      Component type (for typeid) and the registry.
    */
    Component* addComponent(const std::string& name);

    /*
     getComponent<T>()
     -----------------
     Looks up a component by its concrete type. Returns nullptr if absent
     (the C++ equivalent of returning Optional[T]/None in Python).
     *
       auto* m = ball.getComponent<BallMotor>();   // BallMotor* or nullptr
     *
     static_cast is safe here (and cheaper than dynamic_cast) because the map key
     already guarantees that the stored base pointer really is a `T`.
     */
    template <typename T>
    T* getComponent() const {
        auto it = components.find(std::type_index(typeid(T)));
        if (it == components.end()) {
            return nullptr;
        }
        return static_cast<T*>(it->second.get());
    }

    
    // Any component may request its owner's removal. Deferred: the Scene
    // performs the actual deletion at a safe point (never mid-dispatch).
    void requestDestroy() {
      // only allowed to mark to be detroyed no-perpetual objs 
      if(!perpetual_){
        destroy_requested_ = true;
      } 
    }
    void dontDestroyOnLoad()  { perpetual_ = true;  }
    bool isDestroyRequested() const { return destroy_requested_; }
    bool isPerpetual() const { return perpetual_;}
    void notifyDestroy();

        /*
     findComponent<T>()
     ------------------
     Like getComponent<T>(), but matches T and ANY SUBCLASS of T, using
     dynamic_cast over every stored component.

     Why this exists:
       getComponent<T>() uses an EXACT-type key (std::type_index(typeid(T))).
       It therefore returns nullptr when the stored component is a SUBCLASS
       of T (e.g. PaddleCollider is stored as typeid(PaddleCollider), and
       getComponent<BoxCollider>() will NOT find it).

     This method does a linear scan with dynamic_cast, which respects
     inheritance: findComponent<BoxCollider>() WILL return a PaddleCollider.

     Cost: O(number of components), each a dynamic_cast. The scene sizes in
     this engine are small and colliders are looked up once per fixed step,
     so the cost is acceptable. Use it when subtype-matching matters;
     prefer the exact-type getComponent<T>() otherwise.

       // Returns PaddleCollider* (as BoxCollider*) if any Box subclass exists.
       auto* box = obj->findComponent<aurora::BoxCollider>();
     */
    template <typename T>
    T* findComponent() const {
        for (const auto& [type, component] : components) {
            // component is unique_ptr<Component>; try to cast to T*.
            if (T* casted = dynamic_cast<T*>(component.get())) {
                return casted;
            }
        }
        return nullptr;
    }
    
private:
    int id;
    std::string name;

    
    bool destroy_requested_ = false;
    bool perpetual_ = false;
    
    //  non-owning pointer to the input system. The engine (Runtime/Scene)
    // owns the actual IInput; the GameObject merely borrows it.
    IInput* input_ = nullptr;

    // One component per type. The key identifies the concrete type; the value owns
    // the component through the Component base class.
    std::unordered_map<std::type_index, std::unique_ptr<Component>> components;
};

} // namespace aurora