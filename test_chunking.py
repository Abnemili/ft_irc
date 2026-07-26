import socket
import time
import sys

# Server Configuration
HOST = "127.0.0.1"
PORT = 6667
PASSWORD = "0000"

def run_chunk_test():
    print("====================================================")
    print("      ft_irc Packet Fragmentation / Chunk Test      ")
    print("====================================================\n")

    try:
        # 1. Connect socket
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(3.0)  # 3 second timeout for socket operations
        s.connect((HOST, PORT))
        print(f"[+] Connected to server at {HOST}:{PORT}")

        # 2. Chunk 1: Partial PASS command (No newline!)
        chunk1 = f"PASS {PASSWORD[:2]}".encode()
        print(f"[>] Sending Chunk 1: {chunk1!r} (Incomplete command)")
        s.sendall(chunk1)
        time.sleep(1) # Pause to force server to store in buffer without parsing

        # 3. Chunk 2: Rest of PASS + partial NICK
        chunk2 = f"{PASSWORD[2:]}\r\nNIC".encode()
        print(f"[>] Sending Chunk 2: {chunk2!r} (Completes PASS, starts NICK)")
        s.sendall(chunk2)
        time.sleep(1)

        # 4. Chunk 3: Rest of NICK + full USER command
        chunk3 = f"K chunkbot\r\nUSER chunkbot 0 * :Chunk Bot\r\n".encode()
        print(f"[>] Sending Chunk 3: {chunk3!r} (Completes NICK and USER)")
        s.sendall(chunk3)

        # 5. Read response from server
        print("\n[<] Waiting for server response...")
        response = s.recv(2048).decode(errors='replace')
        print("----------------------------------------------------")
        print(f"Raw Server Response:\n{response.strip()}")
        print("----------------------------------------------------")

        # 6. Evaluate Result
        if "001" in response or "Welcome" in response:
            print("\n✅ \033[92m[SUCCESS] TEST PASSED!\033[0m")
            print("Your server correctly buffered and reconstructed the fragmented TCP packets!")
        else:
            print("\n❌ \033[91m[FAILURE] TEST FAILED!\033[0m")
            print("Server did not send 001 RPL_WELCOME. Check if your buffer parsing logic is correct.")

        s.close()

    except ConnectionRefusedError:
        print("\n❌ \033[91m[ERROR] Could not connect to server.\033[0m")
        print(f"Make sure your server is running on {HOST}:{PORT}")
    except socket.timeout:
        print("\n❌ \033[91m[TIMEOUT] Server did not respond in time.\033[0m")
        print("Your server might be waiting indefinitely or dropped the partial data.")
    except Exception as e:
        print(f"\n❌ \033[91m[ERROR] Unexpected error: {e}\033[0m")

if __name__ == "__main__":
    run_chunk_test()