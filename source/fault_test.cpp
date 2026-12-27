
#include <cassert>
#include <array>
#include <vector>
#include <utility>
#include <iostream>
#include "core-src/timers/timer_system.cpp"
constexpr int MAXPLAYERS=64;
constexpr unsigned kInvalidMenuHandle=0;
int notices=0,logs=0,cooldowns=0,closed=0,changes=0;
#define MMU_LOG_WARN(...) (++logs)
void RTV_ChatToAllT(const char*){++notices;}
struct {void OnVoteEndedNoVotes(){++cooldowns;}}g_RTVManager;
struct {void CloseMenu(int,unsigned t){if(t)++closed;}}g_RTVMenus;
struct MapVoteManager{
 bool m_voteActive=true,m_isRTV=true,m_runoffActive=true,m_uiFailed=false;
 std::vector<int> m_options{1},m_playerVotes{1},m_dismissed{1},m_prompted{1};
 float m_voteEndTime=1;
 std::array<unsigned,64> m_ballotMenus{1,2,3};
 int m_countdownTimerId=g_Timers.CreateTimer(1,[]{++changes;});
 int m_reminderTimerId=g_Timers.CreateTimer(1,[]{++changes;});
 int m_verifyTimerId=g_Timers.CreateTimer(1,[]{++changes;});
 void Reset();void StopBallot();void UiFailure(int);
};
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

void MapVoteManager::UiFailure(int slot){
    if(!m_voteActive)return;
    m_uiFailed=true;
    MMU_LOG_WARN("RTV UI failure at slot %d: vote cancelled, no RTV map change.\n",slot);
    Reset();
    g_RTVManager.OnVoteEndedNoVotes();
    RTV_ChatToAllT("RTV UI is unavailable. Vote cancelled; map stays the same.");
}


int main(){
 MapVoteManager vote;
 g_Timers.Process(0);
 vote.UiFailure(1);vote.UiFailure(2);
 g_Timers.Process(10);
 assert(vote.m_uiFailed&&!vote.m_voteActive&&!vote.m_isRTV&&!vote.m_runoffActive);
 assert(vote.m_options.empty()&&vote.m_playerVotes.empty()&&vote.m_prompted.empty());
 assert(closed==3&&logs==1&&notices==1&&cooldowns==1&&changes==0);
 std::cout<<"PASS cancellation: timers stopped, 3 ballots closed, one notification, no scheduled callback\n";
}
