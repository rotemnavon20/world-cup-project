package bgu.spl.net.impl.stomp;

import bgu.spl.net.api.MessageEncoderDecoder;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;

public class StompEncoderDecoder implements MessageEncoderDecoder<String> {
    //fields
    private byte[] bytes = new byte[1024]; 
    private int len = 0; 

    public String decodeNextByte (byte nextByte){
        //end of message
        if (nextByte == '\u0000') {
            String res = new String(bytes, 0, len, StandardCharsets.UTF_8);
            len = 0;
            return res;
        }
        pushByte(nextByte);
        return null;
    }

    public byte[] encode(String message) {
        return (message).getBytes(StandardCharsets.UTF_8);
    }


    //helper method
    private void pushByte(byte nextByte) {
        // if the buffer is full, double its size
        if (len >= bytes.length) {
            bytes = Arrays.copyOf(bytes, len * 2);
        }
        //add the byte to bytes 
        bytes[len++] = nextByte;
    }
}
