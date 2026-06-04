#include <Windows.h>
#include <TlHelp32.h>
#include <shellapi.h>
#include <iostream>
#include <string>
#include <filesystem>

#pragma comment(lib, "shell32.lib")

static constexpr DWORD STEAM_APPID = 1422450;
static constexpr DWORD PROCESS_STALE_SECS = 10;

static constexpr const char* TARGET_PROCESS = "deadlock.exe";
static constexpr const char* WINDOW_TITLE = "Andromeda Injector";

namespace Console
{
static void SetColor(WORD wColor)
{
	SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), wColor);
}

static void PrintBanner()
{
	SetColor(11);
	std::cout << "  ___            _                    _\n";
	std::cout << " / _\\  _ __   __| |_ __ ___  _ __ ___   __| | __ _\n";
	std::cout << "/ /_\\/| '_ \\ / _` | '__/ _ \\| '_ ` _ \\ / _` |/ _` |\n";
	std::cout << "/ /_\\\\ | | | | (_| | | | (_) | | | | | | (_| | (_| |\n";
	std::cout << "\\____/ |_| |_|\\__,_|_|  \\___/|_| |_| |_|\\__,_|\\__,_|\n";
	SetColor(8);
	std::cout << "                        Deadlock Injector\n\n";
	SetColor(7);
}

static void Log(const char* pPrefix, WORD wColor, const char* pMsg)
{
	SetColor(8);
	std::cout << "  [ ";
	SetColor(wColor);
	std::cout << pPrefix;
	SetColor(8);
	std::cout << " ] ";
	SetColor(7);
	std::cout << pMsg << "\n";
}

static void Info(const char* pMsg)
{
	Log("*", 11, pMsg);
}

static void OK(const char* pMsg)
{
	Log("+", 10, pMsg);
}

static void Error(const char* pMsg)
{
	Log("!", 12, pMsg);
}

static void Wait(const char* pMsg)
{
	Log("~", 14, pMsg);
}
} // namespace Console

class CInjector
{
public:
	CInjector(const std::string& szDllPath) : m_szDllPath(szDllPath) {}

	bool Inject()
	{
		if (!std::filesystem::exists(m_szDllPath))
		{
			Console::Error(("DLL not found: " + m_szDllPath).c_str());
			return false;
		}

		Console::Info(("DLL: " + m_szDllPath).c_str());

		const DWORD dwPID = WaitForProcess();
		if (!dwPID)
		{
			Console::Error("Failed to find target process.");
			return false;
		}

		Sleep(2000);

		return InjectLoadLibrary(dwPID);
	}

private:
	DWORD GetProcessID(const char* pszProcessName) const
	{
		DWORD dwPID = 0;

		HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
		if (hSnap == INVALID_HANDLE_VALUE)
			return 0;

		PROCESSENTRY32 pe32{};
		pe32.dwSize = sizeof(PROCESSENTRY32);

		if (Process32First(hSnap, &pe32))
		{
			do
			{
				if (_stricmp(pe32.szExeFile, pszProcessName) == 0)
				{
					dwPID = pe32.th32ProcessID;
					break;
				}
			} while (Process32Next(hSnap, &pe32));
		}

		CloseHandle(hSnap);
		return dwPID;
	}

	// Returns how many seconds the process has been running. 0 on failure.
	static DWORD GetProcessUptimeSecs(DWORD dwPID)
	{
		HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, dwPID);
		if (!hProcess)
			return 0;

		FILETIME ftCreation{}, ftExit{}, ftKernel{}, ftUser{};
		DWORD dwUptime = 0;

		if (GetProcessTimes(hProcess, &ftCreation, &ftExit, &ftKernel, &ftUser))
		{
			FILETIME ftNow{};
			GetSystemTimeAsFileTime(&ftNow);

			ULARGE_INTEGER uliCreate, uliNow;
			uliCreate.LowPart = ftCreation.dwLowDateTime;
			uliCreate.HighPart = ftCreation.dwHighDateTime;
			uliNow.LowPart = ftNow.dwLowDateTime;
			uliNow.HighPart = ftNow.dwHighDateTime;

			// FILETIME is in 100-nanosecond intervals
			const ULONGLONG ullElapsed = uliNow.QuadPart - uliCreate.QuadPart;
			dwUptime = static_cast<DWORD>(ullElapsed / 10'000'000ULL);
		}

		CloseHandle(hProcess);
		return dwUptime;
	}

	static bool KillProcess(DWORD dwPID)
	{
		HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, dwPID);
		if (!hProcess)
			return false;

		const bool bOK = TerminateProcess(hProcess, 0) != FALSE;
		CloseHandle(hProcess);
		return bOK;
	}

	static void LaunchViaSteam()
	{
		Console::Info("Launching Deadlock via Steam URL...");

		char szURL[64];
		wsprintfA(szURL, "steam://rungameid/%lu", STEAM_APPID);
		ShellExecuteA(nullptr, "open", szURL, nullptr, nullptr, SW_SHOWNORMAL);
	}

	DWORD WaitForProcess() const
	{
		Console::Wait(("Waiting for " + std::string(TARGET_PROCESS) + "...").c_str());

		DWORD dwNotFoundTime = 0;
		bool bLaunchAttempted = false;

		while (true)
		{
			const DWORD dwPID = GetProcessID(TARGET_PROCESS);

			if (!dwPID)
			{
				if (!bLaunchAttempted)
				{
					dwNotFoundTime += 1000;
					if (dwNotFoundTime >= 2000)
					{
						bLaunchAttempted = true;
						LaunchViaSteam();
					}
				}

				Sleep(1000);
				continue;
			}

			const DWORD dwUptime = GetProcessUptimeSecs(dwPID);

			if (dwUptime > PROCESS_STALE_SECS)
			{
				char szMsg[128];
				wsprintfA(szMsg, "Process is stale (%lu s). Killing and relaunching...", dwUptime);
				Console::Wait(szMsg);

				if (!KillProcess(dwPID))
					Console::Error("TerminateProcess failed — trying to continue anyway.");

				Sleep(1500);
				LaunchViaSteam();

				Console::Wait(("Waiting for fresh " + std::string(TARGET_PROCESS) + "...").c_str());

				while (true)
				{
					const DWORD dwNewPID = GetProcessID(TARGET_PROCESS);
					if (dwNewPID && GetProcessUptimeSecs(dwNewPID) <= PROCESS_STALE_SECS)
					{
						Console::OK(("Fresh " + std::string(TARGET_PROCESS) + " found (PID: " + std::to_string(dwNewPID) + ")").c_str());
						return dwNewPID;
					}
					Sleep(1000);
				}
			}

			Console::OK(("Found " + std::string(TARGET_PROCESS) + " (PID: " + std::to_string(dwPID)  + ", uptime: " + std::to_string(dwUptime) + "s)").c_str());
			return dwPID;
		}
	}

	bool InjectLoadLibrary(DWORD dwPID) const
	{
		Console::Info("Injecting via LoadLibrary...");
		HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, dwPID);

		if (!hProcess)
		{
			Console::Error(("OpenProcess failed: " + std::to_string(GetLastError())).c_str());
			return false;
		}

		const std::size_t nPathLen = m_szDllPath.length() + 1;
		LPVOID pRemoteMem = VirtualAllocEx(hProcess, nullptr, nPathLen, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

		if (!pRemoteMem)
		{
			Console::Error(("VirtualAllocEx failed: " + std::to_string(GetLastError())).c_str());
			CloseHandle(hProcess);
			return false;
		}

		if (!WriteProcessMemory(hProcess, pRemoteMem, m_szDllPath.c_str(), nPathLen, nullptr))
		{
			Console::Error(("WriteProcessMemory failed: " + std::to_string(GetLastError())).c_str());
			VirtualFreeEx(hProcess, pRemoteMem, 0, MEM_RELEASE);
			CloseHandle(hProcess);
			return false;
		}

		HMODULE hKernel32 = GetModuleHandleA("kernel32.dll");
		if (!hKernel32)
		{
			Console::Error("Failed to get kernel32.dll handle.");
			VirtualFreeEx(hProcess, pRemoteMem, 0, MEM_RELEASE);
			CloseHandle(hProcess);
			return false;
		}

		LPTHREAD_START_ROUTINE pLoadLibrary = reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(hKernel32, "LoadLibraryA"));

		if (!pLoadLibrary)
		{
			Console::Error("Failed to get LoadLibraryA address.");
			VirtualFreeEx(hProcess, pRemoteMem, 0, MEM_RELEASE);
			CloseHandle(hProcess);
			return false;
		}

		HANDLE hThread = CreateRemoteThread(hProcess, nullptr, 0, pLoadLibrary, pRemoteMem, 0, nullptr);
		if (!hThread)
		{
			Console::Error(("CreateRemoteThread failed: " + std::to_string(GetLastError())).c_str());
			VirtualFreeEx(hProcess, pRemoteMem, 0, MEM_RELEASE);
			CloseHandle(hProcess);
			return false;
		}

		WaitForSingleObject(hThread, INFINITE);

		DWORD dwExitCode = 0;
		GetExitCodeThread(hThread, &dwExitCode);

		CloseHandle(hThread);
		VirtualFreeEx(hProcess, pRemoteMem, 0, MEM_RELEASE);
		CloseHandle(hProcess);

		if (!dwExitCode)
		{
			Console::Error("LoadLibrary returned NULL in target process.");
			return false;
		}

		Console::OK("Injection successful!");
		return true;
	}

private:
	std::string m_szDllPath;
};

static std::string GetDefaultDllPath()
{
	char szExePath[MAX_PATH]{};
	GetModuleFileNameA(nullptr, szExePath, MAX_PATH);

	std::string sDir = szExePath;
	sDir = sDir.substr(0, sDir.find_last_of('\\') + 1);
	return sDir + "Andromeda-DeadLock-Base.dll";
}

int main(int argc, char* argv[])
{
	SetConsoleTitleA(WINDOW_TITLE);

	Console::PrintBanner();

	std::string szDllPath = (argc > 1) ? argv[1] : GetDefaultDllPath();

	CInjector injector(szDllPath);

	if (!injector.Inject())
	{
		Console::Error("Injection failed.");
		Console::SetColor(7);
		std::cout << "\n  Press any key to exit...\n";
		std::cin.get();
		return 1;
	}

	return 0;
}
