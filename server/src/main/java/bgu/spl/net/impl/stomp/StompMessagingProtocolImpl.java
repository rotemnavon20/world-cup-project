package bgu.spl.net.impl.stomp;

import java.util.concurrent.ConcurrentHashMap;
import bgu.spl.net.impl.data.Database; 
import bgu.spl.net.impl.data.LoginStatus;

import bgu.spl.net.api.StompMessagingProtocol;
import bgu.spl.net.srv.Connections;
import bgu.spl.net.srv.ConnectionsImpl;

public class StompMessagingProtocolImpl implements StompMessagingProtocol<String> {

    private int connectionId;
    private ConnectionsImpl<String> connections;   
    private boolean shouldTerminate = false;
    private boolean isConnected = false;
    private String currUsername = null;
    // a private map for the client
    private ConcurrentHashMap<String, String> mySubscriptions = new ConcurrentHashMap<>();
    
    //construction
    public void start(int connectionId, Connections<String> connections) {
        this.connectionId = connectionId;
        this.connections = (ConnectionsImpl<String>) connections;
    }

    public void process(String message) {
        
        // check if message is empty
        if (message == null || message.trim().isEmpty()) {
            return;
        } 
        // extract the command
        String command = message.split("\n")[0].trim();

        switch (command) {
            case "CONNECT":
                handleConnect(message);
                break;
            case "SUBSCRIBE":
                handleSubscribe(message);
                break;
            case "UNSUBSCRIBE":
                handleUnsubscribe(message);
                break;
            case "SEND":
                handleSend(message);
                break;
            case "DISCONNECT":
                handleDisconnect(message);
                break;
            default:
                sendError("Unknown command: " +command);
                break; 
        }
    }
        

        public boolean shouldTerminate() {
            return shouldTerminate;
        }


        //helper methods
        private void handleConnect(String msg) {
            if (isConnected) {
                sendError("The user is already logged in");
                return;
            }

            String login = getHeader(msg, "login");
            String passcode = getHeader(msg, "passcode");

            if (login == null || passcode == null) {
                sendError("missing login or passcode header");
                return;
            }
            //checking with the database
            LoginStatus status = Database.getInstance().login(connectionId, login, passcode);

            if (status == LoginStatus.WRONG_PASSWORD) {
                sendError("Wrong password");
                return;
            } else if (status == LoginStatus.ALREADY_LOGGED_IN || status == LoginStatus.CLIENT_ALREADY_CONNECTED) {
                sendError("User already logged in");
                return;
            }

            // case of success
            this.isConnected = true;
            this.currUsername = login;
            connections.send(connectionId, "CONNECTED\nversion:1.2\n\n\u0000");
   }

    private void handleSubscribe(String msg) {
        //channel
        String destination = getHeader(msg, "destination");
        //subscription id
        String subscriptionId = getHeader(msg, "id");

        if (destination != null && subscriptionId != null) {
            // add the channel to the client's private map of subscriptions
            mySubscriptions.put(subscriptionId, destination);
            //the client is now a subscriber of this channel 
            connections.subscribe(destination, connectionId, subscriptionId);
        }
        
        sendReceiptIfNeeded(msg);
    }

    private void handleUnsubscribe(String msg) {
        String subscriptionId = getHeader(msg, "id");
        if (subscriptionId != null && mySubscriptions.containsKey(subscriptionId)) {
            String destination = mySubscriptions.remove(subscriptionId); 
            connections.unsubscribe(destination, connectionId); 
        }
        sendReceiptIfNeeded(msg);
    }

    private void handleSend(String msg) {
        String destination = getHeader(msg, "destination");
        //check if client is subscribed to this channel
        if (!mySubscriptions.containsValue(destination)) {
            sendError("Access Denied: Not subscribed to " + destination);
            return;
        }
        String filename = getHeader(msg, "file"); 
        if (filename != null && this.currUsername != null) {
            // update the data base
             Database.getInstance().trackFileUpload(this.currUsername, filename, destination);
        }
        String body = getBody(msg);

        String msgToSend = "MESSAGE\n" +
                        "destination:" + destination + "\n" +
                        "message-id:" + System.currentTimeMillis() + "\n" + 
                        "subscription:%s\n" + // Placeholder for subscription ID
                        "\n" + 
                        body + "\u0000"; 

        connections.send(destination, msgToSend);
    }

    private void handleDisconnect(String msg) {
        Database.getInstance().logout(connectionId);
        this.isConnected= false;
        sendReceiptIfNeeded(msg); 
        shouldTerminate = true;
        connections.disconnect(connectionId);
    }

    // gets the header content of "header name", null otherwise
    private String getHeader(String msg, String headerName) {
        //split the message into rows
        String[] lines = msg.split("\n");
        for (String line : lines) {
            if (line.startsWith(headerName + ":")) {
                //will return the content of the header
                return line.split(":")[1].trim();
            }
        }
        return null; 
    }

    //gets the body of the message or empty string if the message has no body
    private String getBody(String msg) {
        int splitIndex = msg.indexOf("\n\n");
        if (splitIndex == -1) {
            return "";
        } 
        return msg.substring(splitIndex + 2);
    }

    private void sendReceiptIfNeeded(String msg) {
        String receiptId = getHeader(msg, "receipt");
        if (receiptId != null) {
            connections.send(connectionId, "RECEIPT\nreceipt-id:" + receiptId + "\n\n\u0000");
        }
    }

    private void sendError(String details) {
        connections.send(connectionId, "ERROR\nmessage:" + details + "\n\n\u0000");
        shouldTerminate = true;
        connections.disconnect(connectionId);
    }
}
