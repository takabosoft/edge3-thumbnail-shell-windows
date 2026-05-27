#include <windows.h>
#include "ClassFactory.h"

// {B5197785-357B-483E-946C-7DD03D059B2E}
const CLSID CLSID_Edg3ThumbnailProvider = {0xB5197785, 0x357B, 0x483E, {0x94, 0x6C, 0x7D, 0xD0, 0x3D, 0x05, 0x9B, 0x2E}};

LONG g_cDllRef = 0;

extern "C" HRESULT __stdcall DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppv) {
	if (rclsid == CLSID_Edg3ThumbnailProvider) {
		ClassFactory* factory = new ClassFactory();
		HRESULT hr = factory->QueryInterface(riid, ppv);
		factory->Release();
		return hr;
	}
	return CLASS_E_CLASSNOTAVAILABLE;
}

extern "C" HRESULT __stdcall DllCanUnloadNow() {
	return g_cDllRef == 0 ? S_OK : S_FALSE;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
	(void)lpReserved;

	switch (ul_reason_for_call) {
	case DLL_PROCESS_ATTACH:
		DisableThreadLibraryCalls(hModule);
		break;
	case DLL_THREAD_ATTACH:
		break;
	case DLL_THREAD_DETACH:
		break;
	case DLL_PROCESS_DETACH:
		break;
	}
	return TRUE;
}
