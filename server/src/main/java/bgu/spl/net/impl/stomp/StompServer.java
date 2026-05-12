package bgu.spl.net.impl.stomp;

import java.util.function.Supplier;

import bgu.spl.net.api.MessageEncoderDecoder;
import bgu.spl.net.api.MessagingProtocol;
import bgu.spl.net.api.StompMessagingProtocol;
import bgu.spl.net.srv.Server;

public class StompServer {

    public static void main(String[] args) {
        // TODO: implement this
        
        //check validation of input
        if (args.length < 2) {
            System.out.println("Error: Expected arguments: <port> <server_type>");
            return;
        }

        int port = Integer.parseInt(args[0]);
        String serverType = args[1];
        
        Supplier<StompMessagingProtocol<String>> protocolFactory = () -> new StompMessagingProtocolImpl();
        Supplier<MessageEncoderDecoder<String>> encoderFactory = () -> new StompEncoderDecoder();

        // thread per client server
        if (serverType.equals("tpc")) {
            System.out.println("Starting TPC server on port " + port);
            
            Server.threadPerClient(
                    port,
                    protocolFactory,
                    encoderFactory
            ).serve();
            
        // reactor server
        } else if (serverType.equals("reactor")) {
            System.out.println("Starting Reactor server on port " + port);
            
            Server.reactor(
                    Runtime.getRuntime().availableProcessors(),
                    port,
                    protocolFactory,
                    encoderFactory
            ).serve();

        } else {
            System.out.println("Error: server_type must be 'tpc' or 'reactor'");
        }
    }
}
