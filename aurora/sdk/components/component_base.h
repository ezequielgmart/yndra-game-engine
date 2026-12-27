// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once 
#include <string> 

namespace aurora { 

    // forward class 
    class GameObject;   
    class Component { 

        private: 

            GameObject* owner_; 

            bool enabled_ = true; 
            
        public: 

            explicit Component(GameObject* owner); 
            
            virtual ~Component() = default;

            virtual void onInit(); 

            virtual void onDestroy();
            virtual void onEnable();
            virtual void onDisable();

            virtual void onUpdate(float dt); // dt -> delta time (time between frames) 
            virtual void onFixedUpdate(float fixedDt); // Called once per FIXED timestep by the fixed loop 
            virtual void onCollisionEnter(Component& other);

            virtual void onTriggerEnter(Component& other);
            virtual void onTriggerExit(Component& other);

            virtual std::string getTypeName() const;

            // getters/setters
            void setEnabled(bool value);
            bool isEnabled() const { return enabled_; }

            GameObject* getOwner() const { return owner_; } 
    }; 
}