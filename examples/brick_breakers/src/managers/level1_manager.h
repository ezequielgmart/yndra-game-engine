#pragma once

#include "components/behaviour/custom_behaviour.h"


class Level1Manager : public aurora::CustomBehaviour {

    public: 

        using CustomBehaviour::CustomBehaviour; 

        void onInit() override;
        void onUpdate(float dt) override;

        int getTotalBricks() const;
        bool getBricksFullyLoaded() const;

        void setBricksFullyLoaded(bool value); 
        void setBricksNumber(int value);

        void buildBrickGrid();

    private: 

        bool bricks_fully_loaded = false;
        int bricks_number = 21; 



};