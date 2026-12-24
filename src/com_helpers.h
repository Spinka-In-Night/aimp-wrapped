#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <cstdint>

#include "apiObjects.h"
#include "apiCore.h"

template <typename T>
class ComPtr {
public:
    ComPtr() noexcept : ptr_(nullptr) {}
    ComPtr(T* p, bool addRef = false) noexcept : ptr_(p) {
        if (ptr_ && addRef) ptr_->AddRef();
    }
    ComPtr(const ComPtr& other) noexcept : ptr_(other.ptr_) {
        if (ptr_) ptr_->AddRef();
    }
    ComPtr(ComPtr&& other) noexcept : ptr_(other.ptr_) {
        other.ptr_ = nullptr;
    }
    ~ComPtr() { reset(); }

    ComPtr& operator=(const ComPtr& other) noexcept {
        if (this != &other) {
            if (other.ptr_) other.ptr_->AddRef();
            if (ptr_) ptr_->Release();
            ptr_ = other.ptr_;
        }
        return *this;
    }
    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            reset();
            ptr_ = other.ptr_;
            other.ptr_ = nullptr;
        }
        return *this;
    }

    void reset(T* p = nullptr) noexcept {
        if (ptr_) ptr_->Release();
        ptr_ = p;
    }

    T* get() const noexcept { return ptr_; }
    T** put() noexcept { reset(); return &ptr_; }
    void** putVoid() noexcept { reset(); return reinterpret_cast<void**>(&ptr_); }
    T* operator->() const noexcept { return ptr_; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    T* detach() noexcept {
        T* tmp = ptr_;
        ptr_ = nullptr;
        return tmp;
    }

private:
    T* ptr_;
};

inline std::string WideToUtf8(const wchar_t* wstr, int len = -1) {
    if (!wstr) return {};
    if (len == 0) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, wstr, len, nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr, len, &out[0], needed, nullptr, nullptr);
    if (len == -1 && !out.empty() && out.back() == '\0') out.pop_back();
    return out;
}

inline std::string WideToUtf8(const std::wstring& ws) {
    if (ws.empty()) return {};
    return WideToUtf8(ws.c_str(), static_cast<int>(ws.size()));
}

inline std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &out[0], needed);
    return out;
}

inline ComPtr<IAIMPString> MakeAIMPString(IAIMPCore* core, const wchar_t* text) {
    ComPtr<IAIMPString> str;
    if (!core || !text) return str;
    if (SUCCEEDED(core->CreateObject(IID_IAIMPString, str.putVoid())) && str) {
        str->SetData(const_cast<TChar*>(text), static_cast<int>(wcslen(text)));
    }
    return str;
}

inline std::string AIMPStringToUtf8(IAIMPString* str) {
    if (!str) return {};
    TChar* data = str->GetData();
    int len = str->GetLength();
    if (!data || len <= 0) return {};
    return WideToUtf8(data, len);
}

inline std::wstring AIMPStringToWide(IAIMPString* str) {
    if (!str) return {};
    TChar* data = str->GetData();
    int len = str->GetLength();
    if (!data || len <= 0) return {};
    return std::wstring(data, static_cast<size_t>(len));
}

inline std::string GetPropStringUtf8(IAIMPPropertyList* pl, int propId) {
    if (!pl) return {};
    ComPtr<IAIMPString> s;
    if (SUCCEEDED(pl->GetValueAsObject(propId, IID_IAIMPString, s.putVoid())) && s) {
        return AIMPStringToUtf8(s.get());
    }
    return {};
}

inline double GetPropFloat(IAIMPPropertyList* pl, int propId, double defVal = 0.0) {
    if (!pl) return defVal;
    double v = defVal;
    if (SUCCEEDED(pl->GetValueAsFloat(propId, &v))) return v;
    return defVal;
}

inline int GetPropInt32(IAIMPPropertyList* pl, int propId, int defVal = 0) {
    if (!pl) return defVal;
    int v = defVal;
    if (SUCCEEDED(pl->GetValueAsInt32(propId, &v))) return v;
    return defVal;
}
