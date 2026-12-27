#include "map_vote.h"
#include "src/maplist/tora.h"
#include "result_text.h"
#include "end_of_map.h"
#include "map_change.h"
#include "src/common.h"
#include "src/config/config.h"
#include "src/forwards/forwards.h"
#include "src/lang/translations.h"
#include "src/maplist/map_lister.h"
#include "src/maplist/map_tiers.h"
#include "src/menu/menu_bridge.h"
#include "src/nominate/nominate.h"
#include "src/player/player_manager.h"
#include "src/rtv/rtv_manager.h"
#include "src/timelimit/timelimit.h"
#include "src/utils/print_utils.h"
#include "src/whitelist/whitelist_bridge.h"
#include "utils/log.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <limits>
#include <random>
#include <utility>

MapVoteManager g_MapVoteManager;

static std::default_random_engine g_rng(std::random_device {}());

static constexpr float kMinVoteSeconds = 15.0f;
static constexpr float kJoinPromptSeconds = 15.0f;
static constexpr float kAllVotedSeconds = 5.0f;

static std::string OptionLabel(int slot, const VoteOption &opt);

void MapVoteManager::OnMapStart()
{
	Reset();
    m_uiFailed=false;
	m_matchEnded = false;
}

void MapVoteManager::Reset()
{
	m_voteActive = false;
	m_isRTV = false;
	m_runoffActive = false;
	m_options.clear();
	m_playerVotes.clear();
	m_dismissed.clear();
	m_voteEndTime = 0.0f;
	StopBallot();
}

void MapVoteManager::StopBallot()
{
	g_Timers.KillTimer(m_countdownTimerId);
	m_countdownTimerId = INVALID_TIMER;
	g_Timers.KillTimer(m_reminderTimerId);
	m_reminderTimerId = INVALID_TIMER;
	g_Timers.KillTimer(m_verifyTimerId);
	m_verifyTimerId = INVALID_TIMER;

	for (int i = 0; i < MAXPLAYERS; i++)
	{
		g_RTVMenus.CloseMenu(i, std::exchange(m_ballotMenus[i], kInvalidMenuHandle));

	}
	m_prompted.clear();
}

void MapVoteManager::OnServerEmpty()
{
	// No polling while hibernating, so the download's wall-clock timeout would run out.
	if (m_voteActive || g_MapChanger.IsDownloading())
	{
		CancelVote();
		return;
	}
	// The delay was only for players to read the result.
	g_MapChanger.ChangeNow();
}

void MapVoteManager::CancelVote()
{
	g_MapChanger.Cancel();
	Reset();
	OnChangeGivenBack();
}

void MapVoteManager::OnChangeGivenBack()
{
	g_RTVManager.OnVoteEndedNoVotes();
	g_EndOfMapVote.Rearm();
}

void MapVoteManager::OnMatchLive()
{
	if (m_matchEnded)
	{
		m_matchEnded = false;
		g_EndOfMapVote.Rearm();
	}
}

void MapVoteManager::OnMatchEnded()
{
	if (m_matchEnded)
	{
		return;
	}
	m_matchEnded = true;

	if (g_MapChanger.IsScheduled())
	{
		g_MapChanger.ChangeNow();
		return;
	}

	if (m_voteActive)
	{
		// Keeping or extending the map can no longer win, CountVotes drops their ballots.
		FinishVote();
		return;
	}

	if (m_uiFailed || !g_RTVMenus.Available() || !g_RTVConfig.endOfMapVote.enabled || !g_RTVConfig.mapvote.enabled || g_CS2RTVForwards.FireOnMapVoteStart(false))
	{
		return;
	}
	const MapEntry *picked = PickMatchEndMap();
	if (!picked)
	{
		return;
	}
	// A copy: a forward can reload the map list.
	const MapEntry entry = *picked;
	m_isRTV = false;
	RTV_ChatToAllT("The map has ended. Changing to %s.", RTV_MapLabel(entry).c_str());
	g_MapChanger.Schedule(entry, 0);
	if (g_MapChanger.IsScheduled())
	{
		g_CS2RTVForwards.FireOnMapChangeScheduled(entry.mapName.c_str(), 0);
	}
}

void MapVoteManager::PrintStatus() const
{
	float curtime = RTV_CurTime();
	MMU_LOG_INFO("Vote: active %d, rtv %d, runoff %d, match ended %d, %.0f s left, %d ballot(s), %d dismissed.\n", m_voteActive, m_isRTV,
				 m_runoffActive, m_matchEnded, m_voteActive ? m_voteEndTime - curtime : 0.0f, static_cast<int>(m_playerVotes.size()),
				 static_cast<int>(m_dismissed.size()));
	int total = 0;
	const std::vector<int> votes = CountVotes(total);
	for (size_t i = 0; i < m_options.size(); i++)
	{
		const VoteOption &opt = m_options[i];
		// Without the label's chat colors.
		const std::string label = opt.kind == VoteOptionKind::Map ? RTV_MapLabel(opt.entry, false) : OptionLabel(-1, opt);
		MMU_LOG_INFO("  option %s: %d vote(s)\n", label.c_str(), votes[i]);
	}
}

const MapEntry *MapVoteManager::PickMatchEndMap() const
{
	auto maps = PickRandomMaps(std::numeric_limits<int>::max(), {});
	for (const MapEntry *e : maps)
	{
		if (!e->isWorkshop || mmu::workshop::IsReady(e->FileId()))
		{
			return e;
		}
	}
	return maps.empty() ? nullptr : maps[0];
}

void MapVoteManager::StartVote(bool isRTV, bool announceRefusal)
{
	if (m_voteActive || g_MapChanger.IsScheduled())
	{
		return;
	}

	// A refused petition would otherwise stay over the threshold and ask again every second.
	// The end-of-map vote retries on its own and leaves the petition alone.
	auto refuse = [this, isRTV, announceRefusal](const char *phrase)
	{
		m_options.clear();
		if (announceRefusal)
		{
			RTV_ChatToAllT(phrase);
		}
		if (isRTV)
		{
			g_RTVManager.OnVoteEndedNoVotes();
		}
	};

	if (!g_RTVConfig.mapvote.enabled)
	{
		refuse("Map voting is currently disabled.");
		return;
	}

	// Nobody could cast a vote.
	if (!g_RTVMenus.Available())
	{
		m_uiFailed=true;
        MMU_LOG_WARN("RTV UI unavailable: refused vote. Check renderer and Workshop assets.\n");
        refuse("RTV UI is temporarily unavailable. Map vote not started.");
		return;
	}

	if (g_MapLister.PoolPending())
	{
		refuse("The map pool has not loaded yet, try again shortly.");
		return;
	}

	BuildOptions(g_NominateManager.GetNominations(), isRTV);
	if (std::none_of(m_options.begin(), m_options.end(), [](const VoteOption &opt) { return opt.kind == VoteOptionKind::Map; }))
	{
		refuse("There are no maps to vote for.");
		return;
	}

	if (g_CS2RTVForwards.FireOnMapVoteStart(isRTV))
	{
		refuse("The map vote was blocked by another plugin.");
		return;
	}

	m_uiFailed=false;
    m_isRTV = isRTV;
	m_voteActive = true;
	m_playerVotes.clear();
	m_dismissed.clear();
	m_runoffActive = false;

	ArmVoteTimers();

	SendVoteMenuToAll();
    if(!m_voteActive)return;
	if (!isRTV)
	{
		RTV_ChatToAllT("Map is ending soon - starting the next-map vote...");
	}
	RTV_ChatToAllT("Map vote started!");
}

void MapVoteManager::ArmVoteTimers()
{
	const MapVoteCfg &cfg = g_RTVConfig.mapvote;
	float duration = static_cast<float>(cfg.voteDuration);
	// End before the map does.
	float timeLeft = 0.0f;
	if (g_RTVTimeLimit.GetTimeLeftSeconds(timeLeft))
	{
		duration = std::min(duration, std::max(timeLeft - static_cast<float>(cfg.mapChangeDelay), kMinVoteSeconds));
	}
	m_voteEndTime = RTV_CurTime() + duration;

	if (cfg.countdownInterval > 0)
	{
		float iv = static_cast<float>(cfg.countdownInterval);
		m_countdownTimerId = g_Timers.CreateTimer(
			iv,
			[this]()
			{
				if (!m_voteActive)
				{
					return;
				}
				int secsLeft = static_cast<int>(m_voteEndTime - RTV_CurTime());
				if (secsLeft > 0)
				{
					SendCountdownReminder(secsLeft);
				}
			},
			iv);
	}

	// Without reminders it still brings the ballot to players who joined since.
	const bool remind = cfg.chatChoiceReminder && cfg.chatChoiceInterval > 0;
	const float interval = remind ? static_cast<float>(cfg.chatChoiceInterval) : kJoinPromptSeconds;
	m_reminderTimerId = g_Timers.CreateTimer(interval, [this, remind]() { SendChoiceReminders(remind); }, interval);

	m_verifyTimerId = g_Timers.CreateTimer(duration, [this]() { FinishVote(); });
}

void MapVoteManager::BuildOptions(const std::vector<std::string> &nominations, bool includeNoChange)
{
	m_options.clear();
	int total = std::max(g_RTVConfig.mapvote.options, 1);

	std::vector<std::string> usedNames;

	for (const auto &nom : nominations)
	{
		if (static_cast<int>(m_options.size()) >= total)
		{
			break;
		}
		const MapEntry *e = g_MapLister.FindExact(nom);
		if (!e || !IsPlayable(*e) || g_MapChanger.IsCurrentMap(*e))
		{
			continue;
		}

		VoteOption opt;
		opt.entry = *e;
		opt.label = RTV_MapLabel(*e);
		m_options.push_back(opt);
		usedNames.push_back(e->mapName);
	}

	int remaining = total - static_cast<int>(m_options.size());
	if (remaining > 0)
	{
		auto randoms = PickRandomMaps(remaining, usedNames);
		for (auto *e : randoms)
		{
			VoteOption opt;
			opt.entry = *e;
			opt.label = RTV_MapLabel(*e);
			m_options.push_back(opt);
		}
	}

	// Only RTV votes get "Don't Change Map".
	// On an end-of-map vote it would win and the map would still die at the limit, so extending is the real choice.
	if (includeNoChange)
	{
		VoteOption opt;
		opt.kind = VoteOptionKind::NoChange;
		opt.label = "Don't Change Map";
		m_options.push_back(opt);
	}

	if (g_RTVTimeLimit.IsExtendAvailable())
	{
		// The convar max can leave less headroom than the configured step.
		int minutes = g_RTVConfig.extend.minutes;
		int headroom = g_RTVTimeLimit.GetHeadroomMinutes();
		if (headroom >= 0)
		{
			minutes = std::min(minutes, headroom);
		}

		if (minutes > 0)
		{
			VoteOption opt;
			opt.kind = VoteOptionKind::Extend;
			opt.label = "Extend Map (+%d min)";
			opt.extendMinutes = minutes;
			m_options.push_back(opt);
		}
	}
}

bool MapVoteManager::IsPlayable(const MapEntry &entry)
{
	return !g_MapChanger.HasFailed(entry) && !g_MapLister.IsDead(entry) && (entry.isWorkshop || g_pEngine->IsMapValid(entry.mapName.c_str()));
}

std::vector<const MapEntry *> MapVoteManager::PickRandomMaps(int count, const std::vector<std::string> &exclude) const
{
	const auto &allMaps = g_MapLister.GetMaps();
	std::vector<const MapEntry *> pool;
	std::vector<const MapEntry *> recent;
	for (const auto &e : allMaps)
	{
		// An off-list lookup is a nominator's pick, never a random one.
		if (!e.dynamic && IsPlayable(e) && !g_MapChanger.IsCurrentMap(e) && std::find(exclude.begin(), exclude.end(), e.mapName) == exclude.end())
		{
			(g_MapChanger.IsRecent(e) ? recent : pool).push_back(&e);
		}
	}

	std::shuffle(pool.begin(), pool.end(), g_rng);
	// Last, so they only fill a short ballot.
	std::shuffle(recent.begin(), recent.end(), g_rng);
	pool.insert(pool.end(), recent.begin(), recent.end());
	if (static_cast<int>(pool.size()) > count)
	{
		pool.resize(count);
	}

	return pool;
}

void MapVoteManager::SendVoteMenuToAll()
{
	for (int i = 0; i < MAXPLAYERS; i++)
	{
		if (CanVote(i))
		{
			PromptPlayer(i);
		}
	}
}

bool MapVoteManager::CanVote(int slot, bool tell) const
{
	// Left out of the player count, as for !rtv, so their ballot must not count either.
	if (!g_RTVPlayerManager.IsEligible(slot))
	{
		const PlayerInfo *pi = g_RTVPlayerManager.Get(slot);
		if (tell && pi && pi->inGame && !pi->fakePlayer)
		{
			RTV_PrintToChatT(slot, "Spectators can't vote.");
		}
		return false;
	}
	if (!g_RTVWhitelist.IsPlayerAllowed(slot))
	{
		if (tell)
		{
			RTV_PrintToChatT(slot, "You must be whitelisted to use RTV.");
		}
		return false;
	}
	return true;
}

std::vector<int> MapVoteManager::CountVotes(int &total) const
{
	std::vector<int> votes(m_options.size(), 0);
	total = 0;
	for (const auto &[slot, index] : m_playerVotes)
	{
		// Once the match has ended, keeping or extending the map can no longer win.
		if (!CanVote(slot) || (m_matchEnded && m_options[index].kind != VoteOptionKind::Map))
		{
			continue;
		}
		votes[index]++;
		total++;
	}
	return votes;
}

// The no-change and extend options carry a phrase key as their label, so translate them per viewer.
// Real map options use their language-neutral display name.
static std::string OptionLabel(int slot, const VoteOption &opt)
{
	if (opt.kind == VoteOptionKind::Map)
	{
		return opt.label;
	}
	std::string label = RTV_Translate(slot, opt.label.c_str());
	if (opt.kind == VoteOptionKind::Extend)
	{
		char extendLabel[128];
		snprintf(extendLabel, sizeof(extendLabel), label.c_str(), opt.extendMinutes);
		label = extendLabel;
	}
	return label;
}

void MapVoteManager::AnnounceBallot(const char *phrase, int voter, const VoteOption &opt) const
{
	const char *name = g_RTVPlayerManager.DisplayName(voter);
	// The console copy, in the server's language.
	RTV_PrintToChatT(-1, phrase, name, OptionLabel(-1, opt).c_str());
	for (int i = 0; i < MAXPLAYERS; i++)
	{
		const PlayerInfo *pi = g_RTVPlayerManager.Get(i);
		if (pi && !pi->fakePlayer)
		{
			RTV_PrintToChatT(i, phrase, name, OptionLabel(i, opt).c_str());
		}
	}
}

void MapVoteManager::PromptPlayer(int slot)
{
	m_prompted.insert(slot);
    ShowVoteMenuToPlayer(slot,true);
}

void MapVoteManager::UiFailure(int slot){
    if(!m_voteActive)return;
    m_uiFailed=true;
    MMU_LOG_WARN("RTV UI failure at slot %d: vote cancelled, no RTV map change.\n",slot);
    Reset();
    g_RTVManager.OnVoteEndedNoVotes();
    RTV_ChatToAllT("RTV UI is unavailable. Vote cancelled; map stays the same.");
}

void MapVoteManager::ShowVoteMenuToPlayer(int slot, bool quiet)
{
	if (!m_voteActive || !CanVote(slot, !quiet))
	{
		return;
	}

	const float curtime = RTV_CurTime();

	RTVMenuDef def;
	def.title = RTV_Translate(slot, "Vote for next map");
    def.hudTitle=m_runoffActive?"Runoff vote":"Vote for the next map";
	def.duration = std::max(m_voteEndTime - curtime, 5.0f);
	def.exitButton = true;
	def.closeOnSelect = true;
	def.onExit = [this](int s) { m_dismissed.insert(s); };
	m_dismissed.erase(slot);

	// The tiers in columns, as in the map list.
	const int tierCells = RTV_TierCells(g_MapLister.GetMaps());
	bool classic = false;
	bool vanilla = false;
	RTV_TierModes(classic, vanilla);
	def.columns.push_back({RTV_Translate(slot, "Map"), 0, 0});
	if (classic)
	{
		def.columns.push_back({"CKZ", tierCells, 0});
	}
	if (vanilla)
	{
		def.columns.push_back({"VNL", tierCells, 0});
	}

	auto voted = m_playerVotes.find(slot);
	const int votedIndex = voted != m_playerVotes.end() ? voted->second : -1;
	for (int i = 0; i < static_cast<int>(m_options.size()); i++)
	{
		const VoteOption &opt = m_options[i];
		const bool alreadyVoted = i == votedIndex;

		std::vector<MenuCell> cells;
		const bool mapRow = opt.kind == VoteOptionKind::Map;
		std::string label = mapRow ? RTV_MapNameAndCells(opt.entry, tierCells, cells) : OptionLabel(slot, opt);
		if (alreadyVoted)
		{
			label += " " + RTV_Translate(slot, "[your vote]");
		}

		def.AddItem(label, [this, i](int playerSlot) { CastVote(playerSlot, i); });
        if(!mapRow){
            auto lang=g_RTVMenus.router.language(slot);
            if(lang!=tora::Lang::en){
                auto& name=def.items.back().name;
                if(opt.kind==VoteOptionKind::Extend)
                    name=tora::pick(lang,"","延長 ","延长 ")+std::to_string(opt.extendMinutes)+tora::pick(lang,""," 分鐘"," 分钟");
                else name=tora::pick(lang,"","不換圖","不换图");
            }
        }
		if (alreadyVoted)
		{
			def.items.back().tone = MenuTone::Ok;
		}
		if (mapRow)
		{
			if(opt.entry.toraTagged)def.items.back().name=tora::label(opt.entry);
            def.items.back().cells = std::move(cells);
			def.items.back().details = RTV_TierDetails(opt.entry);
		}
	}

	m_ballotMenus[slot] = g_RTVMenus.ShowMenu(slot, def);
    if(!m_ballotMenus[slot])UiFailure(slot);
}

void MapVoteManager::CastVote(int slot, int index)
{
	// The team can change while the menu is open.
	if (!m_voteActive || !CanVote(slot, true))
	{
		return;
	}

	auto vit = m_playerVotes.find(slot);
	if (vit != m_playerVotes.end())
	{
		// Reopening the menu with !rtv would otherwise let a voter change their pick freely.
		if (!g_RTVConfig.mapvote.revoteEnabled)
		{
			RTV_PrintToChatT(slot, "Revoting is not enabled.");
			return;
		}
		// Toggle: clicking the same option removes the vote
		if (vit->second == index)
		{
			m_playerVotes.erase(vit);
			AnnounceBallot("%s removed their vote for %s", slot, m_options[index]);

			return;
		}
	}
	m_playerVotes[slot] = index;

	AnnounceBallot("%s voted for %s", slot, m_options[index]);

	EndIfAllVoted();
}

void MapVoteManager::EndIfAllVoted()
{
	const float now = RTV_CurTime();
	int cast = 0;
	CountVotes(cast);
	if (!m_voteActive || cast < std::max(g_RTVPlayerManager.GetEligiblePlayerCount(), 1) || m_voteEndTime - now <= kAllVotedSeconds)
	{
		return;
	}

	m_voteEndTime = now + kAllVotedSeconds;
	g_Timers.KillTimer(m_verifyTimerId);
	m_verifyTimerId = g_Timers.CreateTimer(kAllVotedSeconds, [this]() { FinishVote(); });
	RTV_ChatToAllT("All players voted! Vote ending in %d second(s).", static_cast<int>(kAllVotedSeconds));

}

void MapVoteManager::CommandRevote(int slot)
{
	if (!m_voteActive)
	{
		RTV_PrintToChatT(slot, "There is no vote in progress.");
		return;
	}
	if (!CanVote(slot, true))
	{
		return;
	}
	// Only changing a vote is gated. Non-voters can always reopen the menu.
	if (!g_RTVConfig.mapvote.revoteEnabled && m_playerVotes.count(slot))
	{
		RTV_PrintToChatT(slot, "Revoting is not enabled.");
		return;
	}

	ShowVoteMenuToPlayer(slot);
}

void MapVoteManager::CommandVote(int slot)
{
	if (!m_voteActive)
	{
		RTV_PrintToChatT(slot, "There is no vote in progress.");
		return;
	}
	ShowVoteMenuToPlayer(slot);
}

void MapVoteManager::OnPlayerDisconnect(int slot)
{
    if(slot>=0 && slot<MAXPLAYERS)m_ballotMenus[slot]=kInvalidMenuHandle;
	m_dismissed.erase(slot);
	m_prompted.erase(slot);
	m_playerVotes.erase(slot);
}

void MapVoteManager::SendCountdownReminder(int secsLeft)
{
	RTV_ChatToAllT("Map vote ends in %d second(s). Vote now!", secsLeft);
}

void MapVoteManager::SendChoiceReminders(bool remind)
{
	if (!m_voteActive)
	{
		return;
	}
	for (int i = 0; i < MAXPLAYERS; i++)
	{
		if (!CanVote(i) || m_playerVotes.count(i) || (!remind && m_prompted.count(i)))
		{
			continue;
		}
		// Closed on purpose, so nudge instead of forcing the menu back open.
		if (m_dismissed.count(i))
		{
			RTV_PrintToChatT(i, "You haven't voted yet. Type %cvote to vote.", g_RTVConfig.general.HintPrefix());
		}
		else if (!g_RTVMenus.HasMenu(i))
		{
			PromptPlayer(i);
		}
	}
}

void MapVoteManager::UpdateTora(){
    auto& r=g_RTVMenus.router;
    if(!m_voteActive)return;
    if(!r.available()){UiFailure(-1);return;}
    static auto next=std::chrono::steady_clock::time_point{};
    auto now=std::chrono::steady_clock::now();
    if(now<next)return;
    next=now+std::chrono::milliseconds(250);
    int total=0;
    auto tally=CountVotes(total);
    for(int s=0;s<64;++s)if(r.active(s)&&r.active(s)==m_ballotMenus[s])
        r.ui->update(s,r.active(s),tally.data(),int(tally.size()),m_voteEndTime-RTV_CurTime());
}
void MapVoteManager::ResultTora(const std::string& text,const std::string& tw,const std::string& cn){
    auto& r=g_RTVMenus.router;
    if(!r.available())return;
    RTVMenuDef d;
    d.kind=3;d.duration=4;d.title=text;d.AddItem(text,{},true);
    for(int s=0;s<64;++s)if(CanVote(s)&&!g_RTVMenus.HasMenu(s)){
        d.title=tora::pick(r.language(s),text,tw,cn);
        r.show(s,d);
    }
}
void MapVoteManager::FinishVote()
{
    if(m_voteActive && !g_RTVMenus.Available()){UiFailure(-1);return;}
	if (!m_voteActive)
	{
		return;
	}

	m_voteActive = false;
	StopBallot();

	int total = 0;
	std::vector<int> votes = CountVotes(total);
	int maxVotes = *std::max_element(votes.begin(), votes.end());
	// An end-of-map vote, or any after the match ended, must leave a next map.
	const bool mustChange = !m_isRTV || m_matchEnded;

	if (maxVotes == 0)
	{
		std::vector<int> maps;
		for (int i = 0; mustChange && i < static_cast<int>(m_options.size()); i++)
		{
			if (m_options[i].kind == VoteOptionKind::Map)
			{
				maps.push_back(i);
			}
		}
		if (maps.empty())
		{
			ResultTora("No votes \xC2\xB7 Map stays the same","無人投票 · 維持目前地圖","无人投票 · 保持当前地图");
            RTV_ChatToAllT("Nobody voted. Map will not change.");
			g_RTVManager.OnVoteEndedNoVotes();
			return;
		}
		RTV_ChatToAllT(m_matchEnded && !m_playerVotes.empty() ? "The match is over, the map can't be kept. Picking one at random."
															  : "Nobody voted. Picking a map at random.");
		// The only option with a vote, so it wins below.
		votes[maps[std::uniform_int_distribution<size_t>(0, maps.size() - 1)(g_rng)]] = 1;
		maxVotes = 1;
	}

	std::vector<int> topIndices;
	for (int i = 0; i < static_cast<int>(m_options.size()); i++)
	{
		if (votes[i] == maxVotes)
		{
			topIndices.push_back(i);
		}
	}

	int minPct = g_RTVConfig.mapvote.minWinPercentage;
	if (minPct > 0 && topIndices.size() == 1 && !m_runoffActive && !m_matchEnded)
	{
		if (total > 0)
		{
			int pct = (maxVotes * 100) / total;
			if (pct < minPct && g_RTVConfig.mapvote.runoffEnabled)
			{
				// The leader alone would make a one-option runoff, so the runner-up joins it.
				// Below 100% some other option has votes, so a runner-up always exists.
				int secondVotes = 0;
				for (int v : votes)
				{
					if (v < maxVotes)
					{
						secondVotes = std::max(secondVotes, v);
					}
				}
				std::vector<int> runoffIndices = topIndices;
				for (int i = 0; i < static_cast<int>(m_options.size()); i++)
				{
					if (secondVotes > 0 && votes[i] == secondVotes)
					{
						runoffIndices.push_back(i);
					}
				}
				RTV_ChatToAllT("No map reached %d%% - starting runoff vote.", minPct);
				StartRunoff(runoffIndices);
				return;
			}
		}
	}

	if (topIndices.size() > 1)
	{
		if (!m_runoffActive && !m_matchEnded && g_RTVConfig.mapvote.runoffEnabled)
		{
			RTV_ChatToAllT("Tie! Starting runoff vote with the tied maps.");
			StartRunoff(topIndices);
			return;
		}
		if (!mustChange)
		{
			ResultTora("Tie \xC2\xB7 Map stays the same","平手 · 維持目前地圖","平局 · 保持当前地图");
            RTV_ChatToAllT("Tie! The map will NOT be changed.");
			g_RTVManager.OnVoteEndedNoVotes();
			return;
		}
		RTV_ChatToAllT("Tie! Picking one of the tied options at random.");
		topIndices = {topIndices[std::uniform_int_distribution<size_t>(0, topIndices.size() - 1)(g_rng)]};
	}

	int winnerIndex = topIndices[0];

	const VoteOption &winner = m_options[winnerIndex];
    const int count=total?votes[winnerIndex]:0;

	if (winner.kind == VoteOptionKind::Extend)
	{
		ApplyExtendWin(winner.extendMinutes,count);
		return;
	}

	if (winner.kind == VoteOptionKind::NoChange)
	{
        ResultTora(tora::result("Map stays the same",count),"維持目前地圖 · "+std::to_string(count)+" 票","保持当前地图 · "+std::to_string(count)+" 票");
		RTV_ChatToAllT("The map will NOT be changed.");
		g_RTVManager.OnVoteEndedNoVotes();
		return;
	}

	const auto zhResult="勝出："+winner.entry.mapName+" · "+std::to_string(count)+" 票";
    ResultTora(tora::result("Winner: "+winner.entry.mapName,count),zhResult,"胜出："+winner.entry.mapName+" · "+std::to_string(count)+" 票");
    int delaySecs = m_matchEnded ? 0 : g_RTVConfig.mapvote.mapChangeDelay;
	RTV_ChatToAllT("%s won the vote! Map changing in %d second(s).", winner.label.c_str(), delaySecs);

	// Scheduled first, so a CancelVote from a forward takes effect. It clears m_options, hence the copies.
	const std::string winnerMap = winner.entry.mapName;
	const bool isRTV = m_isRTV;
	g_MapChanger.Schedule(winner.entry, delaySecs);

	g_CS2RTVForwards.FireOnMapVoteEnd(winnerMap.c_str(), isRTV);
	if (g_MapChanger.IsScheduled())
	{
		g_CS2RTVForwards.FireOnMapChangeScheduled(winnerMap.c_str(), delaySecs);
	}
}

// By value, not by option ref: the failure path restarts the vote, clearing m_options.
void MapVoteManager::ApplyExtendWin(int minutes,int count)
{
	ExtendResult res = g_RTVTimeLimit.Extend(minutes);
	RTV_AnnounceExtend(res);
    if(res.applied)ResultTora(tora::extended(res.granted,count),"延長 "+std::to_string(res.granted)+" 分鐘 · "+std::to_string(count)+" 票","延长 "+std::to_string(res.granted)+" 分钟 · "+std::to_string(count)+" 票");
    else if(m_isRTV)ResultTora("Extension unavailable \xC2\xB7 Map stays the same","無法延長 · 維持目前地圖","无法延长 · 保持当前地图");

	g_RTVManager.OnVoteEndedNoVotes();

	if (res.applied)
	{
		g_EndOfMapVote.OnMapExtended();
		return;
	}

	// The cap moved between building the option and the vote ending.
	// An RTV vote keeps the map, an end-of-map vote still needs somewhere to go.
	if (m_isRTV)
	{
		return;
	}
	StartVote(false);
}

void MapVoteManager::StartRunoff(const std::vector<int> &tiedIndices)
{
	std::vector<VoteOption> runoffOpts;
	for (int idx : tiedIndices)
	{
		runoffOpts.push_back(m_options[idx]);
	}
	m_options = std::move(runoffOpts);
	m_playerVotes.clear();
	m_dismissed.clear();
	m_runoffActive = true;
	m_voteActive = true;
	ArmVoteTimers();

	SendVoteMenuToAll();
    if(m_voteActive)RTV_ChatToAllT("Runoff vote started!");
}

