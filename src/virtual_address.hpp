#pragma once

// Geode's Android virtual-hook resolver normally constructs a temporary
// PlayLayer/GJBaseGameLayer. Their GJGameState member runs Geometry Dash's
// real constructor, which is not safe during mod static initialization.
// The resolver only reads the object's primary vptr, so provide a raw,
// non-constructed object backed by the game's own exported vtable instead.

#if defined(GEODE_IS_ANDROID)

#include <Geode/binding/GJBaseGameLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/utils/addresser.hpp>

#include <cstddef>
#include <dlfcn.h>

namespace geode::addresser {
namespace detail {
    template <class Class>
    Class* rawVtableInstance(char const* symbol) {
        alignas(Class) static std::byte storage[sizeof(Class)]{};

        static Class* instance = [symbol]() -> Class* {
            auto handle = dlopen("libcocos2dcpp.so", RTLD_NOW);
            if (!handle) {
                return nullptr;
            }

            auto table = reinterpret_cast<void**>(dlsym(handle, symbol));
            if (!table) {
                return nullptr;
            }

            auto object = reinterpret_cast<Class*>(storage);
            // Itanium ABI: the primary address point follows offset-to-top
            // and RTTI entries in the vtable symbol.
            *reinterpret_cast<void***>(object) = table + 2;
            return object;
        }();

        return instance;
    }
}

// Explicit specializations must be visible before generated ModifyDerive
// headers instantiate Addresser::addressOfVirtual for these classes.
template <>
inline PlayLayer* cachedInstance<PlayLayer>() {
    return detail::rawVtableInstance<PlayLayer>("_ZTV9PlayLayer");
}

template <>
inline GJBaseGameLayer* cachedInstance<GJBaseGameLayer>() {
    return detail::rawVtableInstance<GJBaseGameLayer>("_ZTV15GJBaseGameLayer");
}

} // namespace geode::addresser

#endif
