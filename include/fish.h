#pragma once
#include <windows.h>
#include <winternl.h>
#include <intrin.h>

#define FORCEINLINE __forceinline
#define ENSURE(_) if (_()) result = true;

namespace fishantidebug {
	typedef NTSTATUS(NTAPI* _NtQueryInformationProcess)(HANDLE, ULONG, PVOID, ULONG, PULONG);

	FORCEINLINE unsigned char* getPeb() {
		#if defined(_M_X64)
				return reinterpret_cast<unsigned char*>(__readgsqword(0x60));
		#elif defined(_M_IX86)
				return reinterpret_cast<unsigned char*>(__readfsdword(0x30));
		#else
				return nullptr;
		#endif
	}

	FORCEINLINE bool isNtGlobalFlagSet() {
		unsigned char* peb = getPeb();
		if (!peb)
			return false;

		#if defined(_M_X64)
		const ULONG ntGlobalFlag = *reinterpret_cast<ULONG*>(peb + 0xBC);   // x64 PEB->NtGlobalFlag
		#else
		const ULONG ntGlobalFlag = *reinterpret_cast<ULONG*>(peb + 0x68);   // x86 PEB->NtGlobalFlag
		#endif

		return (ntGlobalFlag & 0x70) != 0;
	}

	FORCEINLINE bool isBeingDebuggedFlagSet() {
		unsigned char* peb = getPeb();
		if (!peb)
			return false;

		return peb[0x02]; // BeingDebugged is at 0x02 on both x64 and x86
	}

	FORCEINLINE bool isNtBuildNumberTampered() {
		unsigned char* peb = getPeb();
		if (!peb)
			return false;

		#if defined(_M_X64)
		const USHORT pebBuild = *reinterpret_cast<USHORT*>(peb + 0x120); // x64 PEB->OSBuildNumber
		#else
		const USHORT pebBuild = *reinterpret_cast<USHORT*>(peb + 0xAC);  // x86 PEB->OSBuildNumber
		#endif

		const ULONG KUSER_NTBUILD = *(volatile ULONG*)0x7FFE0260;		 // KUSER_SHARED_DATA->NtBuildNumber

		if (pebBuild != (USHORT)(KUSER_NTBUILD & 0xFFFF))
			return true;

		return false;
	}

	FORCEINLINE bool ensureKdBits() {
		// https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/ns-ntddk-kuser_shared_data
		return *(volatile BOOLEAN*)0x7FFE02D4 != FALSE;
	}

	FORCEINLINE _NtQueryInformationProcess getNtQueryInformationProcess() {
		HMODULE ntdll = GetModuleHandleA("ntdll.dll");
		return ntdll ? (_NtQueryInformationProcess)GetProcAddress(ntdll, "NtQueryInformationProcess") : nullptr;
	}

	FORCEINLINE bool isDebugFlagsZero() {
		_NtQueryInformationProcess NtQueryInformationProcess = getNtQueryInformationProcess();
		if (!NtQueryInformationProcess)
			return false;

		DWORD debugFlags = 0;
		ULONG returned = 0;
		NTSTATUS status = NtQueryInformationProcess(GetCurrentProcess(), 0x1F /* ProcessDebugFlags */, &debugFlags, sizeof(debugFlags), &returned);

		return NT_SUCCESS(status) && debugFlags == 0;
	}

	FORCEINLINE bool hasDebugObject() {
		_NtQueryInformationProcess NtQueryInformationProcess = getNtQueryInformationProcess();
		if (!NtQueryInformationProcess)
			return false;

		HANDLE debugObject = nullptr;
		ULONG returned = 0;
		NTSTATUS status = NtQueryInformationProcess(GetCurrentProcess(), 0x1E /* ProcessDebugObjectHandle */, &debugObject, sizeof(debugObject), &returned);

		return NT_SUCCESS(status) && debugObject != nullptr;
	}

	FORCEINLINE bool hasDebugPort() {
		_NtQueryInformationProcess NtQueryInformationProcess = getNtQueryInformationProcess();
		if (!NtQueryInformationProcess)
			return false;

		DWORD_PTR debugPort = 0;
		ULONG returned = 0;
		NTSTATUS status = NtQueryInformationProcess(GetCurrentProcess(), 0x07 /* ProcessDebugPort */, &debugPort, sizeof(debugPort), &returned);

		return NT_SUCCESS(status) && debugPort != 0;
	}

	FORCEINLINE bool isRemoteDebuggerPresent() {
		BOOL present = FALSE;

		if (!CheckRemoteDebuggerPresent(GetCurrentProcess(), &present))
			return false;

		return present != FALSE;
	}

	FORCEINLINE bool hasHardwareBreakpoints() {
		CONTEXT ctx = {};
		ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;

		if (!GetThreadContext(GetCurrentThread(), &ctx))
			return false;

		return ctx.Dr0 != 0 || ctx.Dr1 != 0 || ctx.Dr2 != 0 || ctx.Dr3 != 0 || (ctx.Dr7 & 0xFF) != 0;
	}

	static bool isDebugging(bool bCloseOnDebug = false) {
		bool result = false;

		ENSURE(isBeingDebuggedFlagSet)
		ENSURE(isNtBuildNumberTampered)
		ENSURE(isNtGlobalFlagSet)
		ENSURE(isRemoteDebuggerPresent)
		ENSURE(isDebugFlagsZero)
		ENSURE(ensureKdBits)
		ENSURE(hasDebugObject)
		ENSURE(hasDebugPort)
		ENSURE(hasHardwareBreakpoints)

		if (bCloseOnDebug && result)
			ExitProcess(-1);

		return result;
	}
}

