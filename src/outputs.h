// Tells other programs when a gun fires, in the way of MAME's network output: a TCP server on this PC, port 8000, that sends
// lines such as "P1_CtmRecoil = 1". MAMEHooker, Hook of the Reaper and the like turn that into a kick of the gun.
#pragma once
void outputs_set(bool on);
bool outputs_blocked();                                   // on, but another program uses the port
int outputs_clients();
void outputs_poll(unsigned shots);                        // every frame, also while the game is paused. Bit 0 to 2: this player fired
