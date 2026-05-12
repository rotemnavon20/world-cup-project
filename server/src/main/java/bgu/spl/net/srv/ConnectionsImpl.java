package bgu.spl.net.srv;

import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ConcurrentLinkedQueue;

public class ConnectionsImpl<T> implements Connections<T> {
   
    //fields
    private final ConcurrentHashMap<Integer, ConnectionHandler<T>> activeConnections;
    private final ConcurrentHashMap<String, ConcurrentHashMap<Integer, String>> chanSubscribers;
    //constructor
    public ConnectionsImpl() {
        //hash map of connected clients and their connection handlers, by ID
        this.activeConnections = new ConcurrentHashMap<>();
        //hash map of connected clients per channel, by ID
        this.chanSubscribers = new ConcurrentHashMap<>();
    }

    public boolean send(int connectionId, T msg) {
        ConnectionHandler<T> clientHandler = activeConnections.get(connectionId);
        if (clientHandler != null) {
            clientHandler.send(msg); 
            return true;
        }
        return false;
    }

    public void send(String channel, T msg) {
        ConcurrentHashMap<Integer, String> subscribers = chanSubscribers.get(channel);
        if (subscribers != null) {
            for (Integer connnectionId : subscribers.keySet()) {
                String subscriptionId = subscribers.get(connnectionId);
                if (msg instanceof String) {
                    String originalMsg = (String) msg;
                    //creating a personalizes message for each subscriber by his subscription Id
                    String personalizedMsg = originalMsg.replace("subscription:%s", "subscription:"+subscriptionId);
                    send(connnectionId , (T) personalizedMsg);
                }
                
            }
        }
    }

    public void disconnect(int connectionId) {
        activeConnections.remove(connectionId);
        for (ConcurrentHashMap<Integer, String> subscribers : chanSubscribers.values()) {
            subscribers.remove(connectionId);
        }

    }


    //helper methods
    //add a client
    public void addConnection(int connectionId, ConnectionHandler<T> handler) {
        activeConnections.put(connectionId, handler);
    }
   
    public void subscribe(String channel, int connectionId, String subscriptionId) {
         //creating a new channel if necessary
        chanSubscribers.putIfAbsent(channel, new ConcurrentHashMap<>());
        // adding the client to the channel
        chanSubscribers.get(channel).put(connectionId, subscriptionId);
    }

    public void unsubscribe(String channel, int connectionId) {
        if (chanSubscribers.containsKey(channel)) {
            chanSubscribers.get(channel).remove(connectionId);
        }
    }


}
