#include "component_registry.h"

#include "components/component_base.h"   

#include <cstdio>   
#include <typeindex>  
#include <utility>  

namespace aurora {

std::vector<std::string> ComponentRegistry::getRegisteredNames() const {
    std::vector<std::string> names;
    names.reserve(factories_.size());
    for (const auto& [name, factory] : factories_) {
        names.push_back(name);
    }
    return names;
}

ComponentRegistry& ComponentRegistry::instance() {
    // Function-local static: created on first use, thread-safe in C++11+.
    static ComponentRegistry registry;
    return registry;
}

void ComponentRegistry::registerFactory(const std::string& name,
                                        const std::type_info& type,
                                        Factory factory) {
    // Keep the first registration and warn on duplicates. Two .cpp files
    // registering the same name is almost always a copy/paste mistake, so we
    // surface it instead of letting the last one win silently.
    auto [it, inserted] = factories_.try_emplace(name, std::move(factory));
    if (!inserted) {
        std::fprintf(stderr,
                     "[ComponentRegistry] Duplicate component name '%s' ignored "
                     "(first registration kept).\n",
                     name.c_str());
        return;   // do not overwrite the reverse index for the first owner
    }

    // Reverse index: the registration macro is the single source of truth for
    // a component's name, so store type -> name once here.
    namesByType_[std::type_index(type)] = name;
}

std::unique_ptr<Component> ComponentRegistry::create(const std::string& name,
                                                     GameObject* owner) const {
    auto it = factories_.find(name);
    if (it == factories_.end()) {
        return nullptr;   // unknown name: caller decides how to react
    }
    return it->second(owner);
}

bool ComponentRegistry::has(const std::string& name) const {
    return factories_.find(name) != factories_.end();
}

const std::string* ComponentRegistry::getTypeName(const std::type_info& type) const {
    // Look up the concrete type in the reverse index. Returns nullptr when the
    // type was never registered (e.g. a component class that is only ever
    // created through addComponent<T>() and never through the macro).
    auto it = namesByType_.find(std::type_index(type));
    return (it == namesByType_.end()) ? nullptr : &it->second;
}

} // namespace aurora