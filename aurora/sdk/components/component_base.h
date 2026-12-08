#pragma once 


namespace aurora { 

    // forward class 
    class GameObject;   
    /* 
        Must have 
        
        1. virtual desctructor 
        2. back poiner al game obj owner
        3. constructor que reciba el owner
        4. getter (getOwner) const
    */
    class Component { 

        private: 

            GameObject* owner_; 
            
        public: 
            // debe recibir un puntero GameObject*, no una referencia
            /*
                Explicit: Con un constructor de un solo argumento de tipo puntero (GameObject*), C++ permite conversiones implícitas peligrosas (que un GameObject* "se convierta" en un  Component
                sin que lo pidas). explicit lo previene:
                */
                explicit Component(GameObject* owner); 
            /* 
                = default en el header funciona aquí porque el único miembro es GameObject* (puntero crudo), que no necesita tipo completo para destruirse. Compara con ~GameObject, que borra unique_ptr<Component> y sí necesitaba .cpp porque 
                Component
                era incompleto.
            */
            virtual ~Component() = default;

            // Called once by GameObject::addComponent, right after construction.
            virtual void onInit(); 

            virtual void onUpdate(float dt); // dt -> delta time (time between frames) 
            
            virtual void onFixedUpdate(float fixedDt); // Called once per FIXED timestep by the fixed loop (not by onUpdate).

            /*

                hook to notify a colision

                Why? 

                * Only the two involved parties receive the call.
                * Predictable order: A first, B second (system-controlled, not a subscription order).
                * No filters: the system already knows who it concerns.
                * Whoever doesn't want to react doesn't overwrite the hook (no-op by default).
                * It's exactly "who's involved" on the Component side.

                example: 
                    a->onCollisionEnter(*b);   // A receives to B
                    b->onCollisionEnter(*a);   // B receives to A

                - Design note: I pass the other Component& (not the GameObject&), because the callback is received by the involved component. The component can call getOwner() to reach the other's GameObject if it needs to (e.g., the ball wants to know if the other is the paddle -> other.getOwner()->getName()). If you prefer to receive GameObject&, let me know and I'll change it.

                
                */
                virtual void onCollisionEnter(Component& other);


            GameObject* getOwner() const { return owner_; } 
    }; 
}