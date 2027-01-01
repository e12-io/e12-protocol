/*
 * Copyright (c) 2023 e12.io
 * All rights reserved.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include <stdio.h>

#include "Arduino.h"
#include "e12_cmds.h"
#include "e12_demo.h"
#include "e12_variants.h"

#define DEBUG 0
#define E12_BUS_ADDRESS 0x30
#define E12_INTR_PIN 3
#define E12HQ_VENDOR_ID 42
#define E12HQ_DEMO_PRODUCT_ID 42

const byte ledPin = LED_BUILTIN;

// Demo pin for relay control on the arduino shield
const byte relayPin = 4;
// Analog pins are numbered 16-31 in the e12 protocol.
// Analog pin A0 is 16, A1 is 17, etc.
const byte analogInPin = 16;
const byte analogOutPin = 17;

#ifdef DEBUG
// Use the built-in LED for debugging purposes
// e.g short blink when the timer/rtc interrupt fires
const byte debug_ledPin = LED_BUILTIN;
#endif

// Create an instance of the e12_demo class with the 
// specified vendor ID

e12_demo demo(E12HQ_VENDOR_ID, E12HQ_VENDOR_ID);

#if !ARDUINO_ARCH_SAMD
#error "This sketch requires an Arduino SAMD (SAMD21) board for RTCZero."
#endif


  volatile byte e12_read_msg = false;
  volatile byte published_info = false;
  void e12_intr_handler() {
#ifdef DEBUG
    digitalWrite(debug_ledPin, true);
#endif
    e12_read_msg = true;
  }

// Configure the interrupt pin for the e12 node
static void e12_intr() {
#if defined(ARDUINO_AVR_UNO)
  pinMode(E12_INTR_PIN, INPUT);  // Requires physical 10k resistor to GND
#else
  pinMode(E12_INTR_PIN, INPUT_PULLDOWN);
#endif
  attachInterrupt(digitalPinToInterrupt(E12_INTR_PIN), e12_intr_handler, HIGH);
}

void setup() {
  // Set the version of the demo firmware. 
  // This is used by the e12 node to determine 
  // if a firmware update is needed.
  const uint32_t version = 0x00010004;  // version 1.0.4

  Serial.begin(115200);
  Serial.println(F("e12 Demo (version): 1.0.4"));


  // Initialize the e12 demo
  demo.begin(&Wire, E12_BUS_ADDRESS);

  // Enable interrupt handling from e12 node
  // once triggered,  read e12 message
  e12_intr();

  // the e12 node might be asleep, let trigger a
  // wakeup to make sure
  demo.wakeup_e12_node();

  // e12 node acts as a bridge and enables control from 
  // Matter or over local wifi. Define the pins available 
  // for control. Pin is a virtual concept
  demo.set_pin_out(ledPin);
  demo.set_pin_out(relayPin);
  demo.set_pin_in(analogInPin);
  demo.set_pin_out(analogOutPin);

  // enable MCU flashing by e12-node
  // you can do other fancy things like need for physically pressing
  // a button etc.
  demo.set_fwr_details(version, mcu_arch_t::ARCH_SAMD21,
                       mcu_flashing_protocol_t::PROTOCOL_BOSSA, true);

  // Set different e12 node properties to control its behavior.
  // as an example here we activate the Wifi and ask e12 node to
  // always fetch its configaration from the server
  e12_node_properties_t p = {0};
  p.REFRESH_CONFIG = true;
  p.ACTIVATE_WIFI = true;
  demo.set_node_properties(&p);
}

void loop() {
  int32_t cmd = 0;
  if ((cmd = demo.demo()) >= 0) {
    switch (cmd) {
      // handle demo commands not part of standard handling
      // e.g library would not know/hard code the wifi auth
      // info
      case E12_SEND_WIFI_AUTH: {
        
        //Note: typically not a good idea to hard code your 
        //wifi credentials in the firmware. This is just for demo purposes.
        //e12-node has captive portal capabilities to allow user to 
        //enter wifi credentials via a secure web page.

        E12_PRINTLN("Executing: e12 wifi auth exchange");
        e12_auth_data_t auth = {0};
        auth.AUTH_WIFI = true;
        strcpy(auth.wifi.ssid, "SSID"); // change to your SSID
        strcpy(auth.wifi.pwd, "SSID_PASSWORD"); // change to your WiFi password
        demo.set_node_auth_credentials(&auth);
      } break;
      default:
        break;
    }
  }

  if (e12_read_msg) {
    demo.on_receive(demo.read());
#if DEBUG
    digitalWrite(debug_ledPin, false);
#endif
    e12_read_msg = false;
    if (!published_info){
      demo.publish_info();
      demo.publish_profile();
      published_info = true;
    } 
  }

  demo.loop();

  // here ideally in a real device you will
  // got to sleep
}
