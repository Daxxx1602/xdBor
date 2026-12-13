#pragma once

// Geode's Android virtual-hook resolver may construct a temporary
// PlayLayer/GJBaseGameLayer. Their GJGameState member invokes game code,
// which is unsafe during mod static initialization. The resolver only needs
// the object's primary vptr, so use aligned storage and the game's vtable.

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
            *reinterpret_cast<void***>(object) = table + 2;
            return object;
        }();

        return instance;
    }
}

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
