# KVStore (Persistent key-value store)

## -Introduction to KVStore:
This is persistent key-value store project coded in C. It stores key value pairs in memory and on a binary file. Multiple stores can be created and managed. The binary log file consists of "put" and "delete" commands. When the store is opened every command is executed into the memory store. This recreates the store that was made during the last session. The log file is constantly updated to match the content of the store. The store is crash proof (deletes half written records at the end of the file) and corruption proof (CRC code used for detection of corruption, the program refuses to open the store). The store does not guarantee storing the information if power ran out. Shutdown is not clean (its designed to run forever), but it recovers previous state (so its as good as a clean shutdown). The tcp-server branch is a buildup of the idea, but made to work over the network. It is designed to work with a layer on top of it, which handles users and correct file names and encryption (its not internet ready, just an engine). I am building an overlay currently, its in another repo (SUNO_KVStore). This project is more for learning or display of concepts, than for use (I am not competing with real modern databases, like RedisDB, which this project remade (a rough remake)). 

### -The record format (in bytes) inside the file is the following:

| (4) CRC | (1) OPERATION (put or delete) | (4) key length | (4) value length | (KL) key | (VL) value | 

### -The following commands are available inside of the store:
- OPEN [name]       - opens the file specified
- PUT [key] [value] -  enter a key-value pair
- GET [key]         -  get value paired with specified key 
- DELETE [key]      -  delete specified key-value pair
- OPTLOG            - optimises the log file, deleting unnecessary lines (only put commands remain)
- CLOSE             - closes the store and the log file

### - Important reminder:
Claude guided me through this project, but it is typed and solved by me. By guided i mean provided some design decisions (including the crc code for protection, record format (beat me to it)), and guided me through safe failing (i was unaware of a lot of things that can fail). Other than that everything else is mine. And beej's (i used the free guide for learning networking). 
