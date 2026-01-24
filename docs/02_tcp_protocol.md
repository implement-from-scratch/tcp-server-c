# Chapter 02: TCP Protocol

## The Handshake Process

Before we can send a single byte of application data, we must establish a connection. TCP is courteous. It does not just barge in; it introduces itself.

We call this the Three Way Handshake.

Everything starts with the Client sending a SYN packet. This stands for Synchronize. The client basically says "I want to connect, and I will start counting my bytes from this random number X."

The Server receives this and sends back a SYN ACK packet. This acknowledges the client's request. The server effectively says "I see your X and expect X plus one next. I agree to connect. I will start counting my bytes from this random number Y."

Finally, the Client sends an ACK packet back to the server. It says "I see your Y and expect Y plus one next."

At this point, both sides have agreed on sequence numbers. They are ready to talk. From a code perspective, `connect()` returns in the client, and `accept()` returns in the server. The channel is open.

## Reliability and Retransmission

The internet is a hostile place. Routers crash. Cables get cut. Wi-Fi signals fade. Packets disappear all the time.

TCP guarantees delivery by keeping a copy of every byte you send until the other side confirms receipt. This is why we have sequence numbers. If I send bytes 100 to 200, I expect the receiver to eventually send back an ACK saying "I have received up to byte 200."

If that ACK does not arrive after a certain time, the sender assumes the data was lost. It retransmits the data. This timeout calculation is one of the most complex parts of TCP. If you wait too long, the connection feels laggy. If you wait too little, you flood the network with useless duplicates. The kernel measures the Round Trip Time constantly to get this right.

## Flow Control

Imagine I am a fast server sending data to an old, slow smartphone. If I send at full speed, I will overwhelm the phone's memory. TCP handles this with a mechanism called the Sliding Window.

Every ACK packet contains a "Window Size" field. This tells the sender how much free space the receiver has in its buffer. If the window size drops to zero, the sender must stop. It cannot send another byte until the receiver processes the data and opens up space.

This is backpressure at the protocol level. It propagates all the way up to your application. When `write()` blocks, it is often because the receiver's window is closed.

## Congestion Control

Flow control protects the receiver. Congestion control protects the network.

If everyone transmits at maximum speed, the intermediate routers get clogged. They start dropping packets. This is congestion.

TCP has algorithms like Reno and CUBIC to detect this. It starts by sending data slowly. If ACKs return quickly, it speeds up. It keeps speeding up until a packet is lost. Packet loss is the signal that we pushed too hard.

When loss occurs, TCP drastically reduces its speed and starts ramping up again cautiously. It is a constant game of finding the limit without breaking the network.

## The End of the Affair

Closing a connection is harder than opening one because we need to be sure both sides are done.

One side sends a FIN packet. "I am finished sending."
The the other side ACK's it. "I heard you."
Then the second side sends its own FIN. "I am also finished."
And the first side ACK's that.

We call this the Four Way Handshake. It allows for a "half closed" state where one side can keep reading even after it stops writing.

## The TIME_WAIT State

Here is a detail that haunts every server developer eventually. When you close a connection, it does not disappear immediately. It lingers in a state called `TIME_WAIT` for a minute or two.

Why?

Imagine the final ACK packet is lost. The other side will retransmit its FIN. If we have completely destroyed our socket, we will likely send back a generic "Reset" or error. The other side will think the connection failed cleanly rather than closed cleanly.

Also, rogue packets from the old connection might still be bouncing around the internet. We want to make sure they expire before we reuse the same port combination for a new connection. `TIME_WAIT` acts as a shield, catching these stragglers.

For high load servers, `TIME_WAIT` can be a problem because it consumes a file descriptor and a port. We can mitigate this with socket options like `SO_REUSEADDR`, but we cannot eliminate the physics of the network. We must design our systems to tolerate it.
