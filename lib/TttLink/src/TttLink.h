#pragma once
// Gateway <-> node messages for project 1. No Arduino or ESP-NOW includes.
//   TttMessages.h  the five message types, as bytes
//   Reliable.h     Outbox/Inbox: sequence numbers, retries, repeated answers
//   Radio.h        what the protocol needs from a radio: send bytes to a MAC address
//   NodeLink.h     the node's side of the conversation
#include "NodeLink.h"
#include "Radio.h"
#include "Reliable.h"
#include "TttMessages.h"
