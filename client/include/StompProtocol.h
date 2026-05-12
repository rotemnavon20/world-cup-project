#pragma once

#include "../include/ConnectionHandler.h"
#include <map>
#include <string>
#include <vector>
#include "../include/event.h" 
#include <mutex>



// TODO: implement the STOMP protocol
class StompProtocol
{
private:
    int subscriptionIdCount;
    int receiptIdCount;
    bool isLoggedIn;
    std::string currentUsername;
    std::mutex eventsMutex;
    //map:channel->subscriptionId
    std::map<std::string, int> topicToSubscriptionId;
    // map: game name -> map: username -> events reported
    std::map<std::string, std::map<std::string, std::vector<Event>>> gameEvents;
    std::map<int, std::string> joinRequestMap;
    std::map<int, std::string> exitRequestMap;
    int disconnectReceiptId;
    bool shouldTerminate;
    

public:
    StompProtocol();
    
    std::string processInput(std::string input);    
    void processServerResponse(std::string serverFrame);
    static std::vector<std::string> split(const std::string &s, char delimiter);
    bool shouldLogout() const;
    
};
