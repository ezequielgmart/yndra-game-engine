// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "component_registry.h"

#include "components/component_base.h"   

#include <cstdio>   
#include <typeindex>  
#include <utility>  

namespace aurora {

std::vector<std::string> ComponentRegistry::getRegisteredNames() const {
    std::vector<std::string> names;
    names.reserve(factories_.size());
    for (const auto& [name, entry] : factories_) {    
        names.push_back(name);
    }
    return names;
}

ComponentRegistry& ComponentRegistry::instance() {
    static ComponentRegistry registry;
    return registry;
}
void ComponentRegistry::registerFactory(const std::string& name,
                                        const std::type_info& type,
                                        Factory factory,
                                        bool unique) {   
    /*
       build the Entry before try_emplace so the unique flag is stored
      together with the factory. try_emplace only moves when the key is new,
      so on a duplicate the existing entry (and its unique flag) is kept.
    */
    Entry newEntry{ std::move(factory), unique };

    auto [it, inserted] = factories_.try_emplace(name, std::move(newEntry));
    if (!inserted) {
        std::fprintf(stderr,
                     "[ComponentRegistry] Duplicate component name '%s' ignored "
                     "(first registration kept).\n",
                     name.c_str());
        return;   // do not overwrite the reverse index for the first owner
    }

    // Reverse index: the registration is the single source of truth for a
    // component's name, so store type -> name once here.
    namesByType_[std::type_index(type)] = name;
}

std::unique_ptr<Component> ComponentRegistry::create(const std::string& name,
                                                     GameObject* owner) const {
    auto it = factories_.find(name);
    if (it == factories_.end()) {
        return nullptr;   // unknown name: caller decides how to react
    }
    //  the factory now lives inside Entry.
    return it->second.factory(owner);
}

bool ComponentRegistry::has(const std::string& name) const {
    return factories_.find(name) != factories_.end();
}

bool ComponentRegistry::isUnique(const std::string& name) const {
    // unknown name -> conservative "unique" so the caller keeps the
    // historical reject-duplicates behavior. Registered entry -> its flag.
    auto it = factories_.find(name);
    if (it == factories_.end()) {
        return true;
    }
    return it->second.unique;
}

const std::string* ComponentRegistry::getTypeName(const std::type_info& type) const {
    auto it = namesByType_.find(std::type_index(type));
    return (it == namesByType_.end()) ? nullptr : &it->second;
}

} // namespace aurora