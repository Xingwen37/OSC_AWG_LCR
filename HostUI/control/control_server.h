/**
 * @file control_server.h
 *
 * TCP line-protocol control server for the simulator (localhost only).
 *
 * Protocol (one command per line, response is one line):
 *   PING                       -> PONG
 *   LCR:SET key=value ...      -> OK | ERR <reason>
 *        keys: primary q d esr z theta   (SI base units, float/scientific)
 *        Partial sets allowed; unspecified fields keep the previous
 *        baseline. Implies drift OFF (UI shows the exact values).
 *   LCR:DRIFT ON|OFF           -> OK | ERR <reason>
 *   LCR:GET                    -> primary=.. q=.. d=.. esr=.. z=.. theta=..
 *                                 drift=ON|OFF mode=AUTO|MANUAL
 *        Values are what the UI currently displays (data-layer snapshot).
 *
 * The same line-command style as the LuaConsole->MCU channel, so this
 * control plane can later be lifted onto the real instrument.
 */
#ifndef CONTROL_SERVER_H
#define CONTROL_SERVER_H

#include <stdbool.h>
#include <stdint.h>

/* Start the server thread listening on 127.0.0.1:port.
 * Returns false if WinSock/bind fails (simulator keeps running without it). */
bool control_server_start(uint16_t port);

#endif /* CONTROL_SERVER_H */
