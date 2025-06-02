#pragma once

#include <string>
#include <Windows.h>

namespace process {
	inline HANDLE process_handle = nullptr;
	bool get_process_handle(const std::wstring& process_name);
	bool read_memory(HANDLE handle, uintptr_t addr, void* buffer, size_t size);
	bool write_memory(HANDLE handle, uintptr_t addr, void* buffer, size_t size);
	bool free_memory(HANDLE handle, uintptr_t addr, size_t size, uint32_t type);
	bool start_thread(HANDLE handle, uintptr_t func);
	uintptr_t alloc_memory(HANDLE handle, size_t size, uint32_t type, uint32_t protect);
	bool close_handle(HANDLE handle);
	HANDLE create_file_w();
}