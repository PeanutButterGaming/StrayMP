#include "pch.h"
#include <enet/enet.h>
#include <cstring>
#include <cstdio>
#include <new>

// Structure to send to other players
struct PlayerData {
    char name[32];
    float x, y, z;
};

class NetworkManager {
public:
    ENetHost* host = nullptr;
    ENetPeer* peer = nullptr;
    bool isHost = false;

    ~NetworkManager() {
        if (host != nullptr) {
            enet_host_destroy(host);
            host = nullptr;
        }
        enet_deinitialize();
    }

    // Initialize the connection
    bool Initialize(bool hostMode, int roomCode) {
        if (roomCode < 0 || roomCode > 65535) {
            return false;
        }

        if (enet_initialize() != 0) {
            return false;
        }

        if (hostMode) {
            ENetAddress address;
            address.host = ENET_HOST_ANY;
            address.port = static_cast<enet_uint16>(roomCode);

            host = enet_host_create(&address, 32, 2, 0, 0);
            isHost = true;
        }
        else {
            host = enet_host_create(nullptr, 1, 2, 0, 0);

            if (host != nullptr) {
                // In a real scenario, use the Host's IP here.
                // For testing, connect to localhost (127.0.0.1).
                ENetAddress serverAddress;
                serverAddress.port = static_cast<enet_uint16>(roomCode);

                if (enet_address_set_host_ip(&serverAddress, "127.0.0.1") != 0) {
                    enet_host_destroy(host);
                    host = nullptr;
                    enet_deinitialize();
                    return false;
                }

                peer = enet_host_connect(host, &serverAddress, 2, 0);
            }
        }
        return host != nullptr;
    }

    // This should be called every frame
    void Update() {
        if (host == nullptr) {
            return;
        }

        ENetEvent event;
        while (enet_host_service(host, &event, 0) > 0) {
            if (event.type == ENET_EVENT_TYPE_RECEIVE) {
                PlayerData* data = (PlayerData*)event.packet->data;
                // Here is where we will eventually update the "Ghost" players
                printf("Received player %s at X:%.2f\n", data->name, data->x);
                enet_packet_destroy(event.packet);
            }
        }
    }

    void SendPlayerData(PlayerData* data) {
        if (host == nullptr || data == nullptr) {
            return;
        }

        ENetPacket* packet = enet_packet_create(data, sizeof(PlayerData), 0);
        if (packet == nullptr) {
            return;
        }

        if (peer != nullptr) {
            enet_peer_send(peer, 0, packet);
        }
        else {
            enet_host_broadcast(host, 0, packet);
        }
        enet_host_flush(host);
    }
};

// C exports provide stable function names for the UE4SS/Lua integration.
extern "C" {
    static NetworkManager* g_NetworkManager = nullptr;

    __declspec(dllexport) bool InitializeNetwork(bool hostMode, int roomCode) {
        if (g_NetworkManager == nullptr) {
            g_NetworkManager = new (std::nothrow) NetworkManager();
            if (g_NetworkManager == nullptr) {
                return false;
            }
        }
        return g_NetworkManager->Initialize(hostMode, roomCode);
    }

    __declspec(dllexport) void SendUpdate(const char* name, float x, float y, float z) {
        if (g_NetworkManager == nullptr || name == nullptr) {
            return;
        }

        PlayerData data{};
        strncpy_s(data.name, sizeof(data.name), name, _TRUNCATE);
        data.x = x;
        data.y = y;
        data.z = z;
        g_NetworkManager->SendPlayerData(&data);
    }

    __declspec(dllexport) void UpdateNetwork() {
        if (g_NetworkManager != nullptr) {
            g_NetworkManager->Update();
        }
    }
}
