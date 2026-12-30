#pragma once
#include <deque>
#include <thread>
#include <mutex>

struct SearchManagerMessage
{
	enum
	{
		SEARCH_FINISHED,
		UCI_COMMAND,
	} type;

};
class SearchManager
{
public:
	SearchManager();
	std::mutex mtx;
	std::deque<SearchManagerMessage> mailbox;
private:
	void routine();
	std::thread thread;
};