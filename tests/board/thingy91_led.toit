// Toit's gpio library on the Thingy:91 (ztoit#74): its RGB LED, no wiring.
// Pin 12 is the PMIC's I2C clock, in the board's reserved-pins.
// Prints "THINGY91-LED PASS" after the first round (the colours are for the eye), then repeats.
import expect show *
import gpio

RESERVED ::= 12
LEDS ::= {"red": 29, "green": 30, "blue": 31}

main:
  print "THINGY91-LED start"
  expect-equals "RESTRICTED_PIN" (catch: gpio.Pin RESERVED --input)
  blink-all
  print "THINGY91-LED PASS"
  while true:
    sleep --ms=3_000
    blink-all

blink-all:
  LEDS.do: | color/string num/int |
    led := gpio.Pin num --output
    led.set 1
    print "led $num $color"
    sleep --ms=500
    led.set 0
    led.close
