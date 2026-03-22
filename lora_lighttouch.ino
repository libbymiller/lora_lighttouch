//a version of https://www.yoyomachines.io/lighttouch using Lora to convey the messages
//based on 
//https://github.com/jgromes/RadioLib/blob/master/examples/SX126x/SX126x_PingPong/SX126x_PingPong.ino
// and
//https://github.com/drefrajo/Instructable_CapacitiveSensor/blob/master/CapacitiveTouch_ESP32/CapacitiveTouch_ESP32.ino
//https://www.instructables.com/ArduinoESP32-Capacitive-Touch-Sensor/


//lora stuff
//radiolib tested on 7.2.0
#include <RadioLib.h>

//xaio esp32 s3 https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/
SX1262 radio = new Module(41, 39, 42, 40);

// flag to indicate that a packet was received
volatile bool receivedFlag = false;

//to exclude packets sent by me
String myName;

// this function is called when a complete packet
// is received by the module
// IMPORTANT: this function MUST be 'void' type
//            and MUST NOT have any arguments!
#if defined(ESP8266) || defined(ESP32)
  ICACHE_RAM_ATTR
#endif
void setFlag(void) {
  // we got a packet, set the flag
  receivedFlag = true;
}

//capacitive touch stuff
#define TOUCHPIN A1 // some pins interfere with lora including A10; A0, A1 ok (i2C)
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#ifdef __AVR__
  #include <avr/power.h>
#endif

// bunch of touch smoothing stuff
// determine how many readings are stored for smoothing
#define SMOOTH 50

// determne when the sensor is understood as "ON"
float multiplier = 1.1;

// smooth data a little:
// the last readings
int previousReadings[SMOOTH];

// used for cycling through the array
int currentIndex = 0;

// the latest reading
int reading;

// calculate the average of the previous readings
int doAverage(){
  // calculate the sum of all previous readings

  unsigned long sum = 0;
  for(int i = 0; i < SMOOTH; i++){
    sum += previousReadings[i];
  }
  int x = sum/SMOOTH;
  // return the sum divided by the number of elements
  // or, in other words, the average of all previous readings
  //Serial.print("av ");
  //Serial.println(x);
  return x;
}

//led - one of these - https://learn.sparkfun.com/tutorials/ws2812-breakout-hookup-guide#addressable-through-hole-led
//DOUT unused
#define PIN 44 //D7 (DIN)
#define LED_COUNT 1

Adafruit_NeoPixel strip = Adafruit_NeoPixel(LED_COUNT, PIN, NEO_RGB + NEO_KHZ400);

void setup() {
  Serial.begin(9600);
  int n = random(9999);
  myName  = String(n);
  pinMode(TOUCHPIN, INPUT);//seems to very gradually creep up otherwise??
  delay(2000);
  
  // initialize LoRa SX1262 with default settings
  Serial.print(F("[SX1262] Initializing ... "));
  int state = radio.begin();
  if (state == RADIOLIB_ERR_NONE) {
    Serial.println(F("success!"));
  } else {
    Serial.print(F("failed, code "));
    Serial.println(state);
    while (true) { delay(10); }
  }

  // set the function that will be called
  // when new packet is received
  radio.setPacketReceivedAction(setFlag);

  // start listening for LoRa packets
  Serial.print(F("[SX1262] Starting to listen ... "));
  state = radio.startReceive();
  if (state == RADIOLIB_ERR_NONE) {
    Serial.println(F("success!"));
  } else {
    Serial.print(F("failed, code "));
    Serial.println(state);
    while (true) { delay(10); }
  }


  //flash red, green, blue as a startup mode
  delay(1000); 
  strip.begin();           // INITIALIZE NeoPixel strip object (REQUIRED)
  strip.show();            // Turn OFF all pixels ASAP
  strip.setBrightness(20);

  strip.setPixelColor(0, strip.Color(255,   0,   0)); // Red
  strip.show(); 
  delay(1000);

  strip.setPixelColor(0, strip.Color(0, 255,   0)); // Green
  strip.show(); 
  delay(1000);

  strip.setPixelColor(0, strip.Color(0,   0, 255)); // Blue
  strip.show(); 
  delay(1000);

  strip.setPixelColor(0, strip.Color(0,   0,   0, 255)); // True white (not RGB white)
  strip.show(); 

  //fill the [previousReadings] array with readings

  for(int i = 0; i < SMOOTH; i++){
    previousReadings[i] = touchRead(TOUCHPIN);
    //Serial.println(previousReadings[i]);
    delay(200);
  }

  //now discard first read which is always way off
  previousReadings[0] = touchRead(TOUCHPIN);

}

int theState = 0;
int rgb = 0;

void colourLoop(){
   if(theState==1){
      Serial.println("colour changing");
      rgb += (256*2);
      strip.setPixelColor(0, strip.gamma32(strip.ColorHSV(rgb)));
      strip.show();
      delay(50);
   }
   if(rgb> 65536){
    rgb = 0;
   }
}

int send = 0;
int random_delay = 0;

void loraloop(){
  if(receivedFlag) {
    // reset flag
    receivedFlag = false;

    // you can read received data as an Arduino String
    String str;
    int state = radio.readData(str);

    if (state == RADIOLIB_ERR_NONE) {
      // packet was successfully received
      Serial.println(F("[SX1262] Received packet!"));

      // print data of the packet
      Serial.print(F("[SX1262] Data:\t\t"));
      Serial.println(str);
      //ignore those sent by me
      if(str.startsWith(myName) || str==""){
         Serial.println("ignoring");
      }else{
         Serial.println("got a packet to act on, changing colour");
         String col = str.substring(5);
         int myCol = col.toInt();
         strip.setPixelColor(0, strip.gamma32(strip.ColorHSV(myCol)));
         strip.show();
      }
    } else if (state == RADIOLIB_ERR_CRC_MISMATCH) {
      // packet was received, but is malformed
      Serial.println(F("CRC error!"));

    } else {
      // some other error occurred
      Serial.print(F("failed, code "));
      Serial.println(state);

    }
  }

  if(send==1){    
    Serial.print("sending packet 5 times: ");
    String myString = String(rgb);
    String toSend = myName + " "+ myString;
    Serial.println(toSend);
    for (int i = 0; i <= 5; i++) {

      random_delay = random(1000);
      delay(random_delay);//blocking but that's ok
      Serial.print("sending with delay ");
      Serial.println(random_delay);
      radio.transmit(toSend);
    }
    send = 2;//hmmm try not to carry on sending!
    radio.startReceive();
  }

}


int counter = 0;

void loop() {

 reading = touchRead(TOUCHPIN);
 /*
 Serial.print("reading ");
 Serial.print(reading);
 Serial.print(" average ");
 Serial.print(doAverage());
 Serial.print(" average() * multiplier ");
 Serial.println(doAverage() * multiplier);
*/

 if(reading > doAverage() * multiplier){
    theState = 1;
    //Serial.println("thestate is 1");
    //Serial.println(r-baseRead);
    // don't use this reading for smoothing
    counter = 0;
    send = 0;
  }else{
    //Serial.println("thestate is 0");
    //Serial.println(r-baseRead);
    theState = 0;
    counter++;
    if(counter > 10 && send == 0 && rgb>0){//three states
      send = 1;
    }
    // use this reading to compensate for environmental changes (i.e. smoothing)
    previousReadings[currentIndex] = reading;

    // set index for the next reading
    currentIndex++;

    // make sure [currentIndex] doesn't get out of bounds
    if(currentIndex >= SMOOTH){
      currentIndex = 0;
    }

  }

  colourLoop();
  loraloop();
  delay(10);//200 breaks lora receieve stuff. I think?

}