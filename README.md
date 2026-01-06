# Rhythm Squid
8-channel mechanical drumcomputer. Makes use of the atmegaDimmer design (8-channel RS485 connected LEDdimmer/solenoid driver) and (for now, still) an ATmegaADK with USB-midi host

## modules
- [actuators](./actuators/) 3D printfiles for solenoid holders, two different types: push and pull
- [atmegaDimmer](./atmegaDimmer/) first generation dimmer/control box, using RS485(dynamixel) protocol, using ATmega88. Programming with (for example) USB asp or AVRISPMKII AVR ISP adapter. In the current source it is possible to set the base-note (lowest note the card responds to) using the sustain pedal signal (hold pedal, press note)
- [microRS485-MIDI](./microRS485-MIDI/) MIDI adapter for controlling dimmer card, for example through ableton. 
- [images](./images/) (just for this manual)
- [rhythmsquid](./rhythmsquid/) design files for squid:
    - [design](./rhythmsquid/design/) design files: laser cut wood, 3D print
    - [electronics](./rhythmsquid/electronics/) schematics (modules)
    - [software](./rhythmsquid/software/) original Arduino sketch, sketch with sync built in, dimmer card source (without base note selection)
    - [tapper](./rhythmsquid/tapper/) more tapper designs (improved plate and 'diaper')

### Dimmer box
![dimmerbox](./images/dimmer.jpg)

With the jumper switches channel selection (0..3), baudrate (low: 115200, high: 1000000), mode (dimmer or pulse-time) can be selected. 

    sideview on dimmercard for squid
                              c0 c1 m  bd
    pwr]_____________________[on on on off]___

    |channel 0:| c0 on,  c1 on            |
    |channel 1:| c0 off, c1 on            |
    |channel 2:| c0 on,  c2 off           |
    |channel 3:| c0 off, c2 off           |
    |mode:     | pulse: on, dimmer: off   |
    |baudrate: | 115200: off, 1000000: on |