#pragma once

#include <windows.h>
#include "ThumbnailProvider.h"

extern LONG g_cDllRef;

class ClassFactory final : public IClassFactory {
public:
	ClassFactory() : refCount_(1) {
		InterlockedIncrement(&g_cDllRef);
	}

	IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
		if (ppv == nullptr) {
			return E_POINTER;
		}
		if (riid == IID_IUnknown || riid == IID_IClassFactory) {
			*ppv = static_cast<IClassFactory*>(this);
			AddRef();
			return S_OK;
		}
		*ppv = nullptr;
		return E_NOINTERFACE;
	}

	IFACEMETHODIMP_(ULONG)
	AddRef() override {
		return InterlockedIncrement(&refCount_);
	}

	IFACEMETHODIMP_(ULONG)
	Release() override {
		ULONG count = InterlockedDecrement(&refCount_);
		if (count == 0) {
			delete this;
		}
		return count;
	}

	IFACEMETHODIMP CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppv) override {
		if (pUnkOuter != nullptr) {
			return CLASS_E_NOAGGREGATION;
		}

		ThumbnailProvider* obj = new ThumbnailProvider();
		HRESULT hr = obj->QueryInterface(riid, ppv);
		obj->Release();
		return hr;
	}

	IFACEMETHODIMP LockServer(BOOL) override {
		return S_OK;
	}

private:
	~ClassFactory() {
		InterlockedDecrement(&g_cDllRef);
	}

	LONG refCount_;
};
