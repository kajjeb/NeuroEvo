#pragma once
// Gateway <-> node messages for project 1. No Arduino or ESP-NOW includes.
//   TttMessages.h  the five message types, as bytes
//   Reliable.h     Outbox/Inbox: sequence numbers, retries, repeated answers
//   Radio.h        what the protocol needs from a radio: send bytes to a MAC address
//   NodeLink.h     the node's side of the conversation
//   HoldButton.h   long-press detector (gateway wipe button)
//   RadioWatch.h   notices a radio that keeps refusing sends, picks the cure to try
//   SendPacer.h    lets packets onto the radio one at a time (next after the send callback)
#include "HoldButton.h"
#include "NodeLink.h"
#include "Radio.h"
#include "RadioWatch.h"
#include "Reliable.h"
#include "SendPacer.h"
#include "TttMessages.h"
