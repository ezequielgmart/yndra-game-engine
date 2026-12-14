#include "paddle_collider.h"
#include "components/registry/component_registry.h"

// Self-register so a level JSON can declare the paddle/wall collider by name.
// The name MUST match the "type" used in the level file.
AURORA_REGISTER_COMPONENT("PaddleCollider", PaddleCollider)