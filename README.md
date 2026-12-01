This is persistent key-value store project coded in C. It stores key value pairs in memory and on a binary file. Multiple stores can be created and managed. The binary log file consists of "put" and "delete" commands. When the store is opened every command is executed into the memory store. This recreates the store that was made during the last session. The log file is constantly updated to match the content of the store. The store is crash proof (deletes half written records at the end of the file) and corruption proof (CRC code used for detection of corruption, the program refuses to open the store). The store does not guarantee storing the information if power ran out. Shutdown is not clean, but it recovers previous state. The tcp-server branch is just what is seems: a server. It is built on top of main, and acts as a server. It is designed to work with a layer on top of it, which handles users and correct file names and encryption. It is designed to run side by side with the top layer (which i have not yet built). The top layer is much more easly made in a more modern language like Java perhaps. 

The record format (in bytes) inside the file is the following:

| (4) CRC | (1) OPERATION (put or delete) | (4) key length | (4) value length | (KL) key | (VL) value | 

The following commands are available inside of the store:
- OPEN [name]       - opens the file specified
- PUT [key] [value] -  enter a key-value pair
- GET [key]         -  get value paired with specified key 
- DELETE [key]      -  delete specified key-value pair
- OPTLOG            - optimizes the log file, deleting redundant
                      lines (only put commands remain)
- CLOSE             - closes the store and the log file

Claude guided me through this project, but it is typed and solved by me.
Claude made some design decisions, like the format, which i did not know i needed,
and guided me through hardening concepts. 