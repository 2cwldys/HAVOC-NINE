// H9 (CHANGE 44): no bot joins while a map loads.
//
// A plugin of the old map asks for a bot with a server command, and the command can still wait in the engine's buffer when the map
// changes. The game runs that buffer itself while the new map loads: worldspawn deletes the old game rules and InstallGameRules
// executes game.cfg (SERVER_EXECUTE) before it makes the new ones. "rcbot addbot" run there called the game's ClientConnect, which
// called into the deleted rules, and the server crashed (a call to address 0; srv174, 2026-12-22). So an "addbot" that comes
// before ServerActivate is kept, and carried out once the map runs, one a frame.
#ifndef BOT_MAPGATE_H
#define BOT_MAPGATE_H

#include <cstddef>
#include <deque>
#include <string>

class CBotMapGate
{
public:
	// more than the bot slots of a server would only be refused later
	static constexpr std::size_t MOST = 32;

	void MapDown() { m_bUp = false; }
	void MapUp() { m_bUp = true; }
	bool IsUp() const { return m_bUp; }

	// true: carry the command out now. False: it is kept, or dropped with MOST of them kept already.
	bool Ask(const std::string& line)
	{
		if (m_bUp)
			return true;
		if (m_Kept.size() < MOST)
			m_Kept.push_back(line);
		return false;
	}

	// a kept command to carry out this frame, in the order they came
	bool Next(std::string& line)
	{
		if (!m_bUp || m_Kept.empty())
			return false;
		line = m_Kept.front();
		m_Kept.pop_front();
		return true;
	}

	std::size_t Kept() const { return m_Kept.size(); }

private:
	bool m_bUp = false;   // rcbot loads with the server only (PT_STARTUP), so before the first map
	std::deque<std::string> m_Kept;
};

extern CBotMapGate gBotMapGate;

#endif
