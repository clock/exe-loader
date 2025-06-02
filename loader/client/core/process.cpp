#include "process.hpp"
#include <TlHelp32.h>
#include "syscall.hpp"

inline_syscall inliner;

typedef struct _CLIENT_ID
{
	PVOID UniqueProcess;
	PVOID UniqueThread;
} CLIENT_ID, * PCLIENT_ID;

typedef struct _UNICODE_STRING
{
	WORD Length;
	WORD MaximumLength;
	WORD* Buffer;
} UNICODE_STRING, * PUNICODE_STRING;

typedef struct _OBJECT_ATTRIBUTES
{
	ULONG Length;
	PVOID RootDirectory;
	PUNICODE_STRING ObjectName;
	ULONG Attributes;
	PVOID SecurityDescriptor;
	PVOID SecurityQualityOfService;
} OBJECT_ATTRIBUTES, * POBJECT_ATTRIBUTES;


namespace process {
	bool get_process_handle(const std::wstring& process_name) {
		HANDLE h_process = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, NULL);
		PROCESSENTRY32 process_entry;

		process_entry.dwSize = sizeof(PROCESSENTRY32);

		do {
			if (!wcscmp(process_entry.szExeFile, process_name.c_str())) {
				CLIENT_ID cid = { HANDLE(process_entry.th32ProcessID), 0 };
				OBJECT_ATTRIBUTES oa;
				oa.Length = sizeof(oa);
				oa.Attributes = 0;
				oa.RootDirectory = 0;
				oa.SecurityDescriptor = 0;
				oa.ObjectName = 0;
				oa.SecurityQualityOfService = 0;
				auto status = inliner.invoke<NTSTATUS>("NtOpenProcess", &process_handle, PROCESS_ALL_ACCESS, &oa, cid);
				close_handle(h_process);
				if (!NT_SUCCESS(status)) {
					printf("NtOpenProcess failed with status: %x\n", status);
				}
				else {
					printf("NtOpenProcess succeeded with status: %x\n", status);
					printf("handle: %x\n", process_handle);
				}

				return true;
			}
		} while (Process32Next(h_process, &process_entry));

		close_handle(h_process);
		return false;
	}

	bool write_memory(HANDLE handle, uintptr_t addr, void* buffer, size_t size) {
		// NtWriteVirtualMemory

		unsigned long long wrote;
		auto status = inliner.invoke<NTSTATUS>("NtWriteVirtualMemory", handle, reinterpret_cast<void*>(addr), buffer, size, &wrote);
		if (!NT_SUCCESS(status)) {
			printf("NtWriteVirtualMemory failed with status: %x\n", status);
			return false;
		}

		//printf("NtWriteVirtualMemory succeeded with status: %x\n", status);
		//printf("wrote: %x\n", wrote);
		return true;
	}

	bool read_memory(HANDLE handle, uintptr_t addr, void* buffer, size_t size) {
		// NtReadVirtualMemory

		return true;
	}

	bool free_memory(HANDLE handle, uintptr_t addr, size_t size, uint32_t type) {
		// NtFreeVirtualMemory

		return true;
	}

	bool start_thread(HANDLE handle, uintptr_t func) {
		// NtCreateThreadEx
		// NtWaitForSingleObject

		HANDLE out = NULL;
		auto status = inliner.invoke<NTSTATUS>("NtCreateThreadEx", &out, THREAD_ALL_ACCESS, NULL, handle, (LPTHREAD_START_ROUTINE)(func), 0, 0, 0, 0, 0);
		if (!NT_SUCCESS(status)) {
			printf("NtCreateThreadEx failed with status: %x\n", status);
			return false;
		}

		status = inliner.invoke<NTSTATUS>("NtWaitForSingleObject", out, 0, 0);
		if (!NT_SUCCESS(status)) {
			printf("NtWaitForSingleObject failed with status: %x\n", status);

			close_handle(out);
			return false;
		}

		if (!close_handle(handle)) {
			printf("failed to close handle\n");
			return false;
		}

		return true;
	}

	uintptr_t alloc_memory(HANDLE handle, size_t size, uint32_t type, uint32_t protect) {
		// NtAllocateVirtualMemory

		void* alloc = nullptr;
		size_t win_size = size;
		auto status = inliner.invoke<NTSTATUS>("NtAllocateVirtualMemory", handle, &alloc, 0, &win_size, type, protect);
		if (!NT_SUCCESS(status)) {
			printf("NtAllocateVirtualMemory failed with status: %x\n", status);
			return {};
		}



		return uintptr_t(alloc);
	}

	bool close_handle(HANDLE handle) {
		// NtClose
		auto status = inliner.invoke<NTSTATUS>("NtClose", handle);
		if (!NT_SUCCESS(status)) {
			printf("NtClose failed with status: %x\n", status);
			return false;
		}

		return true;
	}

	HANDLE create_file_w() {
		// NtCreateFile
		// CreateFileW(L"\\\\.\\PhysicalDrive0", 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);

		HANDLE file_handle;

		auto status = inliner.invoke<NTSTATUS>("NtCreateFile", &file_handle, "\\\\.\\PhysicalDrive0", 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);

		if (!NT_SUCCESS(status)) {
			printf("NtCreateFile failed with status: %x\n", status);
			return NULL;
		}

		return file_handle;
	}
}