#pragma once

namespace aurora { 

    class Box2DCollider; 
    class CircleCollider; 

    class Collider2D { 

        public:
            virtual ~Collider2D() = default;
            // true si este collider intersecta con el otro (despacha por tipo).
            virtual bool overlaps(const Collider2D& other) const = 0;
            // Overloads concretos que implementa cada subclase.
            virtual bool overlapsBox(const Box2DCollider& other) const = 0;
            virtual bool overlapsCircle(const CircleCollider& other) const = 0;

            // Extents para debug/dibujo si los necesitas después.
            virtual float getX() const = 0;
            virtual float getY() const = 0;



    };

    // -- end namespace 
}