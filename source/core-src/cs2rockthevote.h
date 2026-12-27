#ifndef _INCLUDE_RTV_PLUGIN_H_
#define _INCLUDE_RTV_PLUGIN_H_

#include "version_gen.h"
#include <ISmmPlugin.h>
#include <igameevents.h>
#include <engine2/inetworkserverservice.h>
#include <engine2/isource2server.h>
#include <engine2/networkgameserverbase.h>

class CS2RTVPlugin : public ISmmPlugin, public IMetamodListener
{
public:
	bool Load(PluginId id, ISmmAPI *ismm, char *error, size_t maxlen, bool late);
	bool Unload(char *error, size_t maxlen);
	void AllPluginsLoaded();

public: // IMetamodListener
	void OnLevelInit(char const *pMapName, char const *pMapEntities, char const *pOldLevel, char const *pLandmarkName, bool loadGame,
					 bool background);
	void OnLevelShutdown();
	void OnPluginLoad(PluginId id);
	void OnPluginUnload(PluginId id);
	void *OnMetamodQuery(const char *iface, int *ret);

public:
	CS2RTVPlugin();

public: // KHook hook handlers
	KHook::Return<void> Hook_GameFrame(IServerGameDLL *, bool simulating, bool bFirstTick, bool bLastTick);
	KHook::Return<void> Hook_OnClientConnected(IServerGameClients *, CPlayerSlot slot, const char *pszName, uint64 xuid, const char *pszNetworkID,
											   const char *pszAddress, bool bFakePlayer);
	KHook::Return<void> Hook_ClientPutInServer(IServerGameClients *, CPlayerSlot slot, char const *pszName, ClientPutInServerType_t type,
											   uint64 xuid);
	KHook::Return<void> Hook_ClientDisconnect(IServerGameClients *, CPlayerSlot slot, ENetworkDisconnectionReason reason, const char *pszName,
											  uint64 xuid, const char *pszNetworkID);
	KHook::Return<void> Hook_DispatchConCommand(ICvar *, ConCommandRef cmd, const CCommandContext &ctx, const CCommand &args);

private:
	// A late load misses OnLevelInit and every client's connect, so both are replayed from the running server.
	void OnLateLoad();

	KHook::Virtual<IServerGameDLL, void, bool, bool, bool> m_GameFrame;
	KHook::Virtual<IServerGameClients, void, CPlayerSlot, const char *, uint64, const char *, const char *, bool> m_OnClientConnected;
	KHook::Virtual<IServerGameClients, void, CPlayerSlot, char const *, ClientPutInServerType_t, uint64> m_ClientPutInServer;
	KHook::Virtual<IServerGameClients, void, CPlayerSlot, ENetworkDisconnectionReason, const char *, uint64, const char *> m_ClientDisconnect;
	KHook::Virtual<ICvar, void, ConCommandRef, const CCommandContext &, const CCommand &> m_DispatchConCommand;

public:
	const char *GetAuthor()
	{
		return "Shuni";
	}

	const char *GetName()
	{
		return "RTV UI";
	}

	const char *GetDescription()
	{
		return "CS2 KZ map voting and browser. Based on FemboyKZ 1.12.1 and RTV HUD.";
	}

	const char *GetURL()
	{
		return "https://github.com/shuni3360/RTV-UI";
	}

	const char *GetLicense()
	{
		return "AGPL-3.0-or-later";
	}

	const char *GetVersion()
	{
		return "0.4";
	}

	const char *GetDate()
	{
		return __DATE__;
	}

	const char *GetLogTag()
	{
		return PLUGIN_LOGTAG;
	}
};

extern CS2RTVPlugin g_ThisPlugin;

PLUGIN_GLOBALVARS();

#endif //_INCLUDE_RTV_PLUGIN_H_
