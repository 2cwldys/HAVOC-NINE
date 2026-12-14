// msscript: the plugin's few Windows calls, kept apart from the Half-Life headers (windows.h and they clash)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

// Replaces one slot of a game class's vtable, returning what was there (a Ham-style hook)
void *MSPlugin_PatchSlot(void **pVTable, int Slot, void *pNew)
{
	DWORD Old;
	if (!VirtualProtect(&pVTable[Slot], sizeof(void *), PAGE_EXECUTE_READWRITE, &Old))
		return NULL;
	void *pWas = pVTable[Slot];
	pVTable[Slot] = pNew;
	VirtualProtect(&pVTable[Slot], sizeof(void *), Old, &Old);
	return pWas;
}

// Whether the module that holds an address (the game's vtable: TS's own library) is reTS, which exports
// ReTS_GetInterface (AMXX's gamedata chooses its offsets the same way)
bool MSPlugin_ModuleIsReTS(const void *pAddress)
{
	HMODULE hModule = NULL;
	if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)pAddress, &hModule))
		return false;
	return GetProcAddress(hModule, "ReTS_GetInterface") != NULL;
}

// A function that the module holding an address exports; NULL when it has none of that name
void *MSPlugin_ModuleFunction(const void *pAddress, const char *pszName)
{
	HMODULE hModule = NULL;
	if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)pAddress, &hModule))
		return NULL;
	return (void *)GetProcAddress(hModule, pszName);
}

// reTS's player-state interface (rets_api.h), from the game's library: NULL with the original TS. The library is
// found by an address in it, one of the game's functions in Metamod's table (MSPlugin_GameFunction)
struct rets_interface_s;
extern void *MSPlugin_GameFunction();
const rets_interface_s *MSPlugin_ReTS()
{
	static bool s_Asked;
	static const rets_interface_s *s_pReTS;
	if (s_Asked)
		return s_pReTS;
	void *pAddress = MSPlugin_GameFunction();
	if (!pAddress)
		return NULL;
	s_Asked = true;
	HMODULE hModule = NULL;
	if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)pAddress, &hModule))
		return NULL;
	typedef const rets_interface_s *(*getinterface_f)(int);
	getinterface_f pfn = (getinterface_f)GetProcAddress(hModule, "ReTS_GetInterface");
	static const int Versions[] = {12, 10, 9, 8, 6}; // RETS_INTERFACE_VERSION, then older game libraries: whoever uses an entry past 6 asks for the version first
	for (int i = 0; pfn && !s_pReTS && i < (int)(sizeof(Versions) / sizeof(Versions[0])); i++)
		s_pReTS = pfn(Versions[i]);
	return s_pReTS;
}
