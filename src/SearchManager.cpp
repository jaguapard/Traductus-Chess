#include "SearchManager.h"

std::shared_ptr<Search> SearchManager::beginNewSearch(const GameState& gs, const SearchBudgets& budgets)
{
    auto ret = std::make_shared<Search>();
    ret->gs = gs;
    ret->setBudgets(budgets);
    std::lock_guard lck(mtx);
    pendingSearches.push_back(ret);
    return ret;
}

void SearchManager::routine()
{
    while (true)
    {
        std::shared_ptr<Search> current;
        {
            std::lock_guard lck(mtx);
            if (!pendingSearches.empty()) 
            {
                current = pendingSearches.front();
                pendingSearches.pop_front();
            }
        }
        if (!current)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        current->findBestMove();
    }
}
