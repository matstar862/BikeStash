// The part of vise-menu's extension table that BikeStash uses, copied from VISE v0.9.5 (the same in v0.9.10)
// (https://github.com/letilav0/VISE, plugins/vise-menu/src/plugin_menu_registry.hpp and sdk/include/vise.h).
// VISE only ever adds fields at the end of the table, so the order here must stay as it is.
//
// MIT License
//
// Copyright (c) 2026 letilav0
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
#pragma once
#include <cstddef>
#include <cstdint>

typedef int32_t vise_status_t;  // a C enum there; 0 is VISE_OK
static const vise_status_t VISE_OK = 0;
static const uint16_t VISE_MENU_ABI_MAJOR = 1;

typedef uint64_t vise_menu_ext_handle_t;  // 0: none
typedef void(__cdecl* vise_menu_action_fn)(void* user);
typedef void(__cdecl* vise_menu_toggle_fn)(void* user, int32_t enabled);

struct vise_menu_ext_v1 {
    uint32_t size;
    uint16_t abi_major;
    uint16_t abi_minor;
    vise_status_t(__cdecl* register_submenu)(const char* page_id, const char* title, const char* description,
                                             vise_menu_ext_handle_t* out_handle);
    vise_status_t(__cdecl* unregister_submenu)(vise_menu_ext_handle_t handle);  // its rows go with it
    vise_status_t(__cdecl* register_action)(const char* page_id, const char* label, const char* description,
                                            vise_menu_action_fn fn, void* user, vise_menu_ext_handle_t* out_handle);
    vise_status_t(__cdecl* register_toggle)(const char* page_id, const char* label, const char* description,
                                            int32_t initial_value, vise_menu_toggle_fn fn, void* user,
                                            vise_menu_ext_handle_t* out_handle);
    vise_status_t(__cdecl* unregister_item)(vise_menu_ext_handle_t handle);
    vise_status_t(__cdecl* set_toggle_state)(vise_menu_ext_handle_t handle, int32_t enabled);  // doesn't call fn
    int32_t(__cdecl* is_menu_open)(void);  // added in 1.1: check size first
};
typedef const vise_menu_ext_v1*(__cdecl* vise_menu_get_ext_v1_fn)(void);