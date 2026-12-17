#pragma once
#include <windows.h>

namespace pad {
using InputFactory = HRESULT(WINAPI *)(HINSTANCE, DWORD, REFIID, void **, IUnknown *);
extern InputFactory directInputCreateOriginal;

bool patchSlot(void **slot, void *value, void **old);
void installGraphicsHook();
HRESULT WINAPI directInputCreateHook(HINSTANCE instance, DWORD version, REFIID iid,
                                     void **out, IUnknown *outer);
} // namespace pad
