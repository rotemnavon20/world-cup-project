#include "../include/StompProtocol.h"
#include <sstream>
#include <iostream>
#include <fstream>

using namespace std;

// Constructor
StompProtocol::StompProtocol() : 
    subscriptionIdCount(0), 
    receiptIdCount(0), 
    isLoggedIn(false),
    currentUsername(""),
    eventsMutex(), 
    topicToSubscriptionId(),
    gameEvents(),
    joinRequestMap(),
    exitRequestMap(), 
    disconnectReceiptId(-2),
    shouldTerminate(false)
    {}

vector<string> StompProtocol::split(const string &s, char delimiter) {
    vector<string> tokens;
    string token;
    istringstream tokenStream(s);
    while (getline(tokenStream, token, delimiter)) {
        tokens.push_back(token);
    }
    return tokens;
}

string StompProtocol::processInput(string input) {
    
    vector<string> command = split(input, ' ');
    if (command.empty()) {
        return "";
    } 

    string type = command[0];
    string frame = "";

    // ---------------------- LOGIN (CONNECT) ----------------------
    if (type == "login") {
        if (isLoggedIn) {
            cout << "The client is already logged in, log out before trying again" << endl;
            return "";
        }
        
        // login {host:port} {username} {password}
        if (command.size() < 4) {
            cout << "Usage: login {host:port} {user} {pass}" << endl;
            return "";
        }

        string username = command[2];
        string password = command[3];
        
        // update fields
        this->currentUsername = username; 
        this->isLoggedIn = true;
        
        frame += "CONNECT\n";
        frame += "accept-version:1.2\n";
        frame += "host:stomp.cs.bgu.ac.il\n";
        frame += "login:" + username + "\n";
        frame += "passcode:" + password + "\n";
        frame += "\n";
        frame += '\0';
    }

    
    else if (!isLoggedIn) {
        cout << "Please login first" << endl;
        return "";
    }

    // ---------------------- JOIN (Subscribe) ----------------------
    else if (type == "join") {
        if (command.size() < 2) {
            return "";
        }
        string game_name = command[1];
        
        int id = subscriptionIdCount++;
        int receipt = receiptIdCount++;
        this->joinRequestMap[receipt] = game_name;

        topicToSubscriptionId[game_name] = id;

        frame += "SUBSCRIBE\n";
        frame += "destination:/topic/" + game_name + "\n"; 
        frame += "id:" + to_string(id) + "\n";
        frame += "receipt:" + to_string(receipt) + "\n";
        frame += "\n";
        frame += '\0';
    }

    // ---------------------- EXIT (Unsubscribe) ----------------------
    else if (type == "exit") {
        if (command.size() < 2) {
            return "";
        } 

        string game_name = command[1];

        if (topicToSubscriptionId.find(game_name) == topicToSubscriptionId.end()) {
            cout << "Error: You are not subscribed to " << game_name << endl;
            return "";
        }

        int id = topicToSubscriptionId[game_name];
        topicToSubscriptionId.erase(game_name);
        int receipt = receiptIdCount++;
        this->exitRequestMap[receipt] = game_name;

        frame += "UNSUBSCRIBE\n";
        frame += "id:" + to_string(id) + "\n";
        frame += "receipt:" + to_string(receipt) + "\n";
        frame += "\n";
        frame += '\0';
    }

    // ---------------------- REPORT (SEND) ----------------------
    else if (type == "report") {
        if (command.size() < 2) {
            return "";
        }
        string file_path = command[1];

        names_and_events nne;
        try {
            nne = parseEventsFile(file_path);
        } catch (...) {
            cout << "Error parsing file: " << file_path << endl;
            return "";
        }

        string game_name = nne.team_a_name + "_" + nne.team_b_name;

        // saving the events
        // lock - prevent adding an event while saving the events
        {
            std::lock_guard<std::mutex> lock(eventsMutex); 
            for (const Event& event : nne.events) {
                gameEvents[game_name][this->currentUsername].push_back(event);
            }

        }

        for (const Event& event : nne.events) {
            string tempFrame = "SEND\n";
            tempFrame += "destination:/topic/" + game_name + "\n";
            tempFrame += "file:" + file_path + "\n";
            tempFrame += "\n"; 
            
            tempFrame += "user:" + this->currentUsername + "\n";
            tempFrame += "team a:" + nne.team_a_name + "\n";
            tempFrame += "team b:" + nne.team_b_name + "\n";
            tempFrame += "event name:" + event.get_name() + "\n";
            tempFrame += "time:" + to_string(event.get_time()) + "\n";
            
            tempFrame += "general game updates:\n";
            for (auto const& [key, val] : event.get_game_updates()) {
                tempFrame += key + ":" + val + "\n";
            }
            
            tempFrame += "team a updates:\n";
            for (auto const& [key, val] : event.get_team_a_updates()) {
                tempFrame += key + ":" + val + "\n";
            }
            
            tempFrame += "team b updates:\n";
            for (auto const& [key, val] : event.get_team_b_updates()) {
                tempFrame += key + ":" + val + "\n";
            }
            
            tempFrame += "description:\n" + event.get_discription() + "\n";
            tempFrame += '\0'; 
            
            frame += tempFrame; 
        }
        
        cout << "Reported events from " << file_path << endl;
    }

    // ---------------------- SUMMARY ----------------------
    else if (type == "summary") {
        // summary {game_name} {user} {file}
        if (command.size() < 4) {
            cout << "Usage: summary {game_name} {user} {file}" << endl;
            return "";
        }
        
        string game_name = command[1];
        string user = command[2];
        string file = command[3];

        // lock - prevent adding an event in the middle of the summary
        {
            std::lock_guard<std::mutex> lock(eventsMutex);

            // looking for new information
            if (gameEvents.find(game_name) == gameEvents.end() || 
                gameEvents[game_name].find(user) == gameEvents[game_name].end()) {
                cout << "No events found for user " << user << " in game " << game_name << endl;
                return "";
            }

            //statistics
            map<string, string> general_stats;
            map<string, string> team_a_stats;
            map<string, string> team_b_stats;
            
            const vector<Event>& events = gameEvents[game_name][user];

            for (const auto& event : events) {
                for (auto const& [key, val] : event.get_game_updates()) general_stats[key] = val;
                for (auto const& [key, val] : event.get_team_a_updates()) team_a_stats[key] = val;
                for (auto const& [key, val] : event.get_team_b_updates()) team_b_stats[key] = val;
            }

            // writing to the file
            ofstream outfile(file);
            if (outfile.is_open()) {
                string title = game_name;
                size_t underscore = title.find('_');
                if (underscore != string::npos) {
                    title.replace(underscore, 1, " vs ");
                }
                outfile << title << endl;
                outfile << "Game stats:" << endl;
                
                outfile << "General stats:" << endl;
                for (auto const& [key, val] : general_stats) outfile << key << ": " << val << endl;
                
                string team_a = game_name.substr(0, game_name.find('_'));
                string team_b = game_name.substr(game_name.find('_') + 1);

                outfile << team_a << " stats:" << endl; 
                for (auto const& [key, val] : team_a_stats) outfile << key << ": " << val << endl;

                outfile << team_b << " stats:" << endl; 
                for (auto const& [key, val] : team_b_stats) outfile << key << ": " << val << endl;

                outfile << "Game event reports:" << endl;
                for (const auto& event : events) {
                    outfile << event.get_time() << " - " << event.get_name() << ":" << endl << endl;
                    outfile << event.get_discription() << endl << endl;
                }
                outfile.close();
                cout << "Summary created in " << file << endl;
            } else {
                cout << "Error opening file " << file << endl;
            }
        } 
        
        return "";
    }

    // ---------------------- LOGOUT (DISCONNECT) ----------------------
    else if (type == "logout") {
        if (!isLoggedIn) return "";

        int receipt = receiptIdCount++;
        this->disconnectReceiptId = receipt;
        
        frame += "DISCONNECT\n";
        frame += "receipt:" + to_string(receipt) + "\n";
        frame += "\n";
        frame += '\0';
        
        this->isLoggedIn = false;
        this->currentUsername = "";
    }

   
    return frame;
}

//helper method - handling massages from the server

void StompProtocol::processServerResponse(string serverFrame) {
    stringstream string_stream(serverFrame);
    string line;
    getline(string_stream, line); // Read the command (for example: MESSAGE)

    if (line == "CONNECTED") {
        std::cout << "login successful" << std::endl;
    }
    
    else if (line == "ERROR") {
        string error_msg;
        while (getline(string_stream, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) break;

            if (line.find("message:") == 0) { 
                error_msg = line.substr(8); 
            }
        }
        
        if (!error_msg.empty()) {
            std::cout << error_msg << std::endl;
        } else {
             std::cout << "Error received from server" << std::endl;
        }
    }

    else if (line == "MESSAGE") {
        // Variables to hold data
        string game_name;
        string user;
        string event_name;
        string description;
        int time = 0;
        map<string, string> general_updates;
        map<string, string> team_a_updates;
        map<string, string> team_b_updates;
        
        // Flag to indicate which map to update currently
        string current_section = ""; 

        while (getline(string_stream, line)) {
            
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;

            // Identify main headers
            if (line.find("destination:/") != string::npos) {
                game_name = line.substr(13); 
            }
            else if (line.find("user:") == 0) user = line.substr(5);
            else if (line.find("event name:") == 0) event_name = line.substr(11);
            else if (line.find("time:") == 0) {
                // try to convert the time from string to integer, making sure that "time" is an integer
                try {
                    time = stoi(line.substr(5)); 
                //check for all kinds of exceptions
                } catch (...) {
                    
                }
            }

            // Identify update section headers
            else if (line == "general game updates:") current_section = "general";
            else if (line == "team a updates:") current_section = "team_a";
            else if (line == "team b updates:") current_section = "team_b";
            else if (line == "description:") current_section = "description";

            else if (current_section == "description") {
                description += line + "\n";
            }
            else if (line.find(':') != string::npos) {
                // Split line into key and value
                int splitPos = line.find(':');
                string key = line.substr(0, splitPos);
                string val = line.substr(splitPos + 1);

                if (current_section == "general") general_updates[key] = val;
                else if (current_section == "team_a") team_a_updates[key] = val;
                else if (current_section == "team_b") team_b_updates[key] = val;
            }
        }

        if (user == currentUsername) {
            return; // ignore the messages that I sent 
        }

        // Thread safe storage in the map 
        if (!game_name.empty() && !user.empty()) {
            string team_a_name = "";
            string team_b_name = "";
            size_t underscorePos = game_name.find('_');
            
            if (underscorePos != string::npos) {
                team_a_name = game_name.substr(0, underscorePos);
                team_b_name = game_name.substr(underscorePos + 1);
            } else {
                team_a_name = game_name; 
            }

            // construction of the event
            Event receivedEvent(
                team_a_name,      
                team_b_name,   
                event_name,      
                time,             
                general_updates,  
                team_a_updates,   
                team_b_updates,   
                description       
            );
            
            // locking while saving in the map of game events
            {
                std::lock_guard<std::mutex> lock(eventsMutex);
                gameEvents[game_name][user].push_back(receivedEvent);
            }
        }
    }
    else if (line == "RECEIPT") {
        int receipt_id = -1;
        while (getline(string_stream, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            if (line.find("receipt-id:") == 0) {
                try { receipt_id = stoi(line.substr(11)); } catch (...) {}
            }
        }

        if (joinRequestMap.count(receipt_id)) {
            std::cout << "Joined channel " << joinRequestMap[receipt_id] << std::endl;
            joinRequestMap.erase(receipt_id);
        }
        else if (exitRequestMap.count(receipt_id)) {
            std::cout << "Exited channel " << exitRequestMap[receipt_id] << std::endl;
            exitRequestMap.erase(receipt_id);
        }
        else if (receipt_id == this->disconnectReceiptId) { 
            std::cout << "Disconnected from server. Press enter to exit." << std::endl;
            this->shouldTerminate = true; 
        }
    }
    
}
//helper method
    bool StompProtocol::shouldLogout() const { 
        return shouldTerminate; 
    }