// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "ui_flat.h"
#include "components/registry/component_registry.h"

namespace aurora {

// Register with the base macro (only macro your registry provides).
// NOTE: isUnique comes from ComponentRegistry::isUnique(name) at lookup
// time; if your registry has no separate "unique macro", uniqueness is
// handled away from the macro. Check component_registry.h — most likely
// you register as unique through a different helper, or don't need it.
AURORA_REGISTER_COMPONENT("UIFlat", UIFlat)

} // namespace aurora