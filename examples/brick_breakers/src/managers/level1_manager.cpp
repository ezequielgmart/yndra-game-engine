#pragma once
#include "level1_manager.h"
#include "components/registry/component_registry.h"
#include "src/components/brick_factory.h"
// #include "systems/input/key.h"      
#include "systems/input/IInput.h"  



void Level1Manager::onInit(){

    

    if(!getBricksFullyLoaded()){
        
        buildBrickGrid();
    }

    
 }

void Level1Manager::onUpdate(float dt){
    aurora::IInput* in = input();
    if (!in) return;



    // Nothing to build here anymore.
    // (Keep input polling / other per-frame logic if you need it later.)
    (void)dt;
}


void Level1Manager::buildBrickGrid(){

    // Context/decisions: layout belongs to the LEVEL.
    const int   columns       = 8;
    const int   rows          = 3;
    const float originX       = 150.0f;
    const float originY       = 60.0f;
    const float stepX         = brickBreakers::kBrickWidth  + 4.0f;   // width + column gap
    const float stepY         = brickBreakers::kBrickHeight + 8.0f;   // height + row gap

    int created = 0;

    for (int r = 0; r < rows; ++r) {

        for (int c = 0; c < columns; ++c) {
            const float x = originX + c * stepX;
            const float y = originY + r * stepY;
            if (brickBreakers::createBrick(x, y)) ++created;
        }

    }

    setBricksNumber(created);
    setBricksFullyLoaded(true);
}
int Level1Manager::getTotalBricks() const {
    return bricks_number; 
}

bool Level1Manager::getBricksFullyLoaded() const {
    return bricks_fully_loaded; 
} 

void Level1Manager::setBricksFullyLoaded(bool value){
    bricks_fully_loaded = value; 
}

void Level1Manager::setBricksNumber(int value){
    
    bricks_number = value; 
}

// needs to include this .cpp or know the concrete type.
AURORA_REGISTER_COMPONENT("Level1Manager", Level1Manager)