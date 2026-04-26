from yolobit import *
from aiot_dht20 import DHT20
from aiot_rgbled import RGBLed
from machine import Pin, SoftI2C
import config

PIN_FAN = pin0
PIN_RGB = pin1.pin
PIN_LIGHT_SENSOR = pin2
PIN_SERVO_DOOR = pin3


# i2c_bus = SoftI2C(Pin(22), Pin(21))
dht20 = DHT20()
rgb_led = RGBLed(PIN_RGB, 4)

def scale_value(value, in_min, in_max, out_min, out_max):
    return round ((value - in_min) * (out_max - out_min) / (in_max - in_min) + out_min)

def set_fan_speed(percent):
    val = scale_value (percent, 0, 100, 0, 1023)
    PIN_FAN.write_analog(val)

def set_door_angle(angle):
    PIN_SERVO_DOOR.servo_write(angle)

def read_light_level():
    light_val = PIN_LIGHT_SENSOR.read_analog()
    return scale_value(light_val, 0, 4095, 0, 100)