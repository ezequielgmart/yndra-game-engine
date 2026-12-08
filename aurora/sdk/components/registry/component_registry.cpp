#include "component_registry.h"

#include "components/component_base.h"   // FULL definition of Component.
                                          // Required because create() returns a
                                          // std::unique_ptr<Component>: destroying
                                          // or returning one needs the complete type.
                                          
#include <cstdio>   // std::fprintf, std::stderr
#include <utility>  // std::move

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

void ComponentRegistry::registerFactory(const std::string& name, Factory factory) {
    // Keep the first registration and warn on duplicates. Two .cpp files
    // registering the same name is almost always a copy/paste mistake, so we
    // surface it instead of letting the last one win silently.
    auto [it, inserted] = factories_.try_emplace(name, std::move(factory));
    if (!inserted) {
        std::fprintf(stderr,
                     "[ComponentRegistry] Duplicate component name '%s' ignored "
                     "(first registration kept).\n",
                     name.c_str());
    }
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

} // namespace aurora