// TODO: implement the STOMP client
#include <stdlib.h>
#include "../include/ConnectionHandler.h"
#include "../include/StompProtocol.h"
#include <thread>
#include <iostream>
#include <vector>
#include <sstream>

using namespace std;

//reads from the socket
void connectionReader(ConnectionHandler *connectionHandler, bool *shouldTerminate, StompProtocol& protocol) {
    while (!(*shouldTerminate)) {
        string answer;
        
        bool result = connectionHandler->getFrameAscii(answer, '\0');
        
        if (!result) {
            std::cout << "Disconnected. Exiting..." << std::endl;
            if (!answer.empty()) {
                protocol.processServerResponse(answer);
            }
            *shouldTerminate = true;
            break;
        }

        int len = answer.length();
        if (len > 0 && answer[len - 1] == '\n') {
            answer.resize(len - 1);
        }
        
        protocol.processServerResponse(answer);
        std::cout << answer << std::endl;

        if (protocol.shouldLogout()) {
            *shouldTerminate = true;
            break; 
        }
    }
}

//reads from keyboard
int main(int argc, char *argv[]) {
    
    ConnectionHandler *connection = nullptr;
    StompProtocol protocol; 
    
    bool shouldTerminate = false; 
    bool isConnected = false;     

    std::thread *listenerThread = nullptr; 

    while (!shouldTerminate) {
        const short bufsize = 1024;
        char buf[bufsize];
        
        // reading a line from the keyboard when the user types a command
        std::cin.getline(buf, bufsize);
        string line(buf);
        
        if (line.empty()){
            continue;
        } 

        vector<string> command = StompProtocol::split(line, ' ');
        string commandType = command[0];

        // check if its a "LOGIN" command
        if (commandType == "login") {
            if (isConnected) {
               std::cout<< "user is already logged in"<< std::endl;
            } 
            else {
                if (command.size() >= 2) {
                    string hostPort = command[1];
                    size_t colon_position = hostPort.find(':');
                    
                    if (colon_position != string::npos) {
                        string host = hostPort.substr(0, colon_position);
                        short port = (short)stoi(hostPort.substr(colon_position + 1));
                        connection = new ConnectionHandler(host, port);
                        if (!connection->connect()) {
                            std::cerr << "Could not connect to server" << std::endl;
                            delete connection;
                            connection = nullptr;
                            continue; 
                        }
                        
                        isConnected = true;
                        //creating the listener thread
                        listenerThread = new std::thread(connectionReader, connection, &shouldTerminate, std::ref(protocol));
                    }
                }
            }
        }

        //proccessing the command and send it 
        string frameToSend = protocol.processInput(line);

        if (!frameToSend.empty()) {
            if (!isConnected) {
                std::cout << "Error: No active connection. Please login first." << std::endl;
            } else {
                if (!connection->sendBytes(frameToSend.c_str(), frameToSend.length())) {
                    std::cout << "Disconnected. Exiting...\n" << std::endl;
                    shouldTerminate = true;
                }
            }
        }

        // log out
        if (commandType == "logout" && isConnected) {
             isConnected = false; 
        }
    }

    if (listenerThread != nullptr) {
        listenerThread->join(); //waiting for the other thread to finish
        delete listenerThread;
    }
    
    if (connection != nullptr) {
        connection->close();
        delete connection;
    }

    return 0;
}