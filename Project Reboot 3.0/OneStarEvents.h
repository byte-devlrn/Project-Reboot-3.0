#pragma once

#include <string>
#include <thread>
#include <ctime>

#include <windows.h>
#include <winhttp.h>

#pragma comment(lib, "winhttp.lib")

namespace OneStarEvents
{
    inline const std::string& MatchId()
    {
        static const std::string Id = std::to_string(static_cast<long long>(std::time(nullptr)));
        return Id;
    }

    inline std::string Escape(const std::string& Input)
    {
        std::string Output;
        for (char c : Input)
        {
            if (c == '"' || c == '\\')
                Output += '\\';
            if (static_cast<unsigned char>(c) >= 0x20)
                Output += c;
        }
        return Output;
    }

    inline std::string Post(const std::string& Body)
    {
        HINTERNET Session = WinHttpOpen(L"OneStar", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        std::string Response;

        if (!Session)
            return Response;

        WinHttpSetTimeouts(Session, 500, 500, 500, 500); // runs on the game thread, the backend is local

        HINTERNET Connection = WinHttpConnect(Session, L"127.0.0.1", 3552, 0);
        if (Connection)
        {
            HINTERNET Request = WinHttpOpenRequest(Connection, L"POST", L"/onestar/match/event", nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
            if (Request)
            {
                const wchar_t* Headers = L"Content-Type: application/json";
                if (WinHttpSendRequest(Request, Headers, static_cast<DWORD>(-1), (LPVOID)Body.data(), static_cast<DWORD>(Body.size()), static_cast<DWORD>(Body.size()), 0))
                {
                    if (WinHttpReceiveResponse(Request, nullptr))
                    {
                        char Buffer[1024];
                        DWORD Read = 0;

                        while (WinHttpReadData(Request, Buffer, sizeof(Buffer), &Read) && Read > 0)
                            Response.append(Buffer, Read);
                    }
                }
                WinHttpCloseHandle(Request);
            }
            WinHttpCloseHandle(Connection);
        }

        WinHttpCloseHandle(Session);
        return Response;
    }

    // Returns the backend's answer (empty if it could not be reached).
    // X/Y are world coordinates, the backend turns them into a named location (responses/poi.json).
    inline std::string Send(const std::string& Type, const std::string& Player, float X, float Y, const std::string& Name = "")
    {
        if (Player.empty())
            return "";

        const std::string Body = "{\"type\":\"" + Type + "\",\"player\":\"" + Escape(Player) + "\",\"matchId\":\"" + MatchId()
            + "\",\"x\":" + std::to_string(static_cast<int>(X)) + ",\"y\":" + std::to_string(static_cast<int>(Y))
            + ",\"name\":\"" + Escape(Name) + "\"}";
        return Post(Body);
    }
}
