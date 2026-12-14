#pragma once
#include "components/component_base.h"

namespace aurora {

class GameObject;   // forward decl  

class Transform : public Component {

    public:
        explicit Transform(GameObject* owner);

        // ---- FROZEN API (Python bridge relies on these exact signatures) ----
        void setPosition(float x, float y);
        void setX(float x);
        void setY(float y);
        void setRotation(float rotation); 
        void setScale(float scale);

        float getX() const { return x; }
        float getY() const { return y; }
        float getRotation() const { return rotation; }
        float getScale() const { return scale; }
                
        // Paired getter for setPosition(). Returns (x, y) by value.
        std::pair<float,float> getPosition() const;
        


    private:
        float x{0.0f};
        float y{0.0f};
        float rotation{0.0f};
        float scale{1.0f}; 
};

/* namespace aurora */
}  