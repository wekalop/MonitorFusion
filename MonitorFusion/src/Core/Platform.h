#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <Windows.h>
#include <windowsx.h>
#include <shellscalingapi.h>

#include <d3d11.h>
#include <d3d11_1.h>
#include <d3d11_4.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>

#include <wrl/client.h>

#include <memory>
#include <vector>
#include <array>
#include <string>
#include <span>
#include <optional>
#include <functional>
#include <algorithm>
#include <atomic>
#include <thread>
#include <chrono>
#include <queue>
#include <mutex>

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dxguid.lib")

using Microsoft::WRL::ComPtr;

namespace monitorfusion {

using namespace DirectX;

template<typename T>
struct Result {
    T value;
    HRESULT hr;
    bool valid;
    
    static Result Ok(T val) { return { val, S_OK, true }; }
    static Result Err(HRESULT h) { return { T{}, h, false }; }
};

template<typename T>
using SafePtr = std::shared_ptr<T>;

template<typename T>
using UniquePtr = std::unique_ptr<T>;

} // namespace monitorfusion
