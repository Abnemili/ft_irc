#!/bin/bash

# Configuration
PORT=6667
PASS="0000"
HOST="127.0.0.1"

# Formatting
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

PASSED_COUNT=0
FAILED_COUNT=0

echo -e "${BLUE}====================================================${NC}"
echo -e "${BLUE}   ft_irc Intensive Protocol & Edge-Case Suite      ${NC}"
echo -e "${BLUE}====================================================${NC}\n"

# Verify server reachability
nc -z $HOST $PORT 2>/dev/null
if [ $? -ne 0 ]; then
    echo -e "${RED}[FATAL] Server is not listening on $HOST:$PORT.${NC}"
    echo "Start your server with: ./ircserv $PORT $PASS"
    exit 1
fi

assert_test() {
    TEST_NAME="$1"
    PAYLOAD="$2"
    EXPECTED_REGEX="$3"
    DELAY="${4:-1}"

    echo -n "Running: $TEST_NAME... "
    
    RESPONSE=$(printf "$PAYLOAD" | nc -w $DELAY $HOST $PORT 2>&1)

    if echo "$RESPONSE" | grep -E -q "$EXPECTED_REGEX"; then
        echo -e "${GREEN}[PASS]${NC}"
        ((PASSED_COUNT++))
    else
        echo -e "${RED}[FAIL]${NC}"
        echo -e "   ${YELLOW}Expected pattern:${NC} $EXPECTED_REGEX"
        echo -e "   ${YELLOW}Got raw response:${NC}\n$RESPONSE\n"
        ((FAILED_COUNT++))
    fi
}

echo -e "${YELLOW}--- SECTION 1: AUTHENTICATION & STATE ENGINE ---${NC}"

# 1. Unregistered Blocking
assert_test "Block JOIN before PASS/NICK/USER" \
            "JOIN #test\r\n" \
            "451"

# 2. Wrong Password Rejection
assert_test "Reject Incorrect Password (464)" \
            "PASS wrongpass\r\nNICK bot1\r\nUSER bot1 0 * :Bot\r\n" \
            "464"

# 3. Successful Full Registration
assert_test "Valid Registration Sequence (001 Welcome)" \
            "PASS $PASS\r\nNICK alpha\r\nUSER alpha 0 * :Alpha User\r\n" \
            "001"

# 4. Out-of-Order Registration (NICK/USER before PASS)
assert_test "NICK/USER sent prior to PASS" \
            "NICK beta\r\nUSER beta 0 * :Beta\r\nPASS $PASS\r\n" \
            "001|464|451" # Server should either accept once PASS is received or handle pre-pass state safely

echo -e "\n${YELLOW}--- SECTION 2: PARSER & BUFFERING EDGE CASES ---${NC}"

# 5. Non-standard line delimiter (\n only without \r)
assert_test "Handle bare \\n delimiter (without \\r)" \
            "PASS $PASS\nNICK gamma\nUSER gamma 0 * :Gamma\n" \
            "001"

# 6. Concatenated Multiple Commands in 1 TCP Packet
assert_test "Process Concatenated Multi-Command Stream" \
            "PASS $PASS\r\nNICK delta\r\nUSER delta 0 * :Delta\r\nJOIN #streamchan\r\nPRIVMSG #streamchan :Hello Stream\r\n" \
            "353|JOIN"

# 7. Command with Leading Whitespace & Empty Lines
assert_test "Safely Ignore Leading Whitespace & Empty Lines" \
            "\r\n   \r\n  PASS $PASS\r\n  NICK epsilon\r\nUSER epsilon 0 * :Epsilon\r\n" \
            "001"

echo -e "\n${YELLOW}--- SECTION 3: CONCURRENCY & COLLISION TESTS ---${NC}"

# 8. Active Client Collision
(printf "PASS $PASS\r\nNICK active_user\r\nUSER active 0 * :Active\r\n"; sleep 3) | nc $HOST $PORT >/dev/null 2>&1 &
BG_PID=$!
sleep 0.4

assert_test "Nickname Collision Prevention (433)" \
            "PASS $PASS\r\nNICK active_user\r\nUSER duplicate 0 * :Dup\r\n" \
            "433"

assert_test "Case-Insensitive Nick Collision (ACTIVE_USER vs active_user)" \
            "PASS $PASS\r\nNICK ACTIVE_USER\r\nUSER duplicate2 0 * :Dup2\r\n" \
            "433"

kill $BG_PID 2>/dev/null

echo -e "\n${YELLOW}--- SECTION 4: CHANNEL & COMMAND LOGIC ---${NC}"

# 9. Topic Command Operations
assert_test "Query Topic on Empty Channel (331 or 332)" \
            "PASS $PASS\r\nNICK topic_bot\r\nUSER tbot 0 * :Topic Bot\r\nJOIN #topic_room\r\nTOPIC #topic_room\r\n" \
            "331|332"

# 10. Private Messaging Non-Existent Target
assert_test "PRIVMSG to non-existent nickname (401 ERR_NOSUCHNICK)" \
            "PASS $PASS\r\nNICK msg_bot\r\nUSER mbot 0 * :Msg Bot\r\nPRIVMSG ghost_user_999 :hello\r\n" \
            "401"

# 11. Empty PRIVMSG Payload
assert_test "PRIVMSG missing message body (412 ERR_NOTEXTTOSEND)" \
            "PASS $PASS\r\nNICK msg_bot2\r\nUSER mbot2 0 * :Msg Bot2\r\nPRIVMSG #somechan :\r\n" \
            "412|404|411"

echo -e "\n${BLUE}====================================================${NC}"
echo -e "Tests Completed: ${GREEN}$PASSED_COUNT Passed${NC} | ${RED}$FAILED_COUNT Failed${NC}"
echo -e "${BLUE}====================================================${NC}"

if [ $FAILED_COUNT -eq 0 ]; then
    exit 0
else
    exit 1
fi