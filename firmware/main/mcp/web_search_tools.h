#ifndef NB3_WEB_SEARCH_TOOLS_H
#define NB3_WEB_SEARCH_TOOLS_H

// Registers self.web.search: the robot itself calls the Tavily search API
// over HTTPS, no helper on a PC. The API key is compiled in from
// firmware/.env (NB3_TAVILY_API_KEY); without one the tool is not offered.
void RegisterWebSearchTools();

#endif  // NB3_WEB_SEARCH_TOOLS_H
