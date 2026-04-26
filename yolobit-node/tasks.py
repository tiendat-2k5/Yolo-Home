import uasyncio as asyncio
from hardware import *
# import music
from mqtt import *

LIGHT_THRESHOLD = 30

state = {
    "temp": 0, "humid": 0, #nhiet do va do am
    "light": 0, "fan_speed": 0, "led_button": 0, "tem_upper": 29, # lien quan den cong tac bat tat den quat va chinh nhiet do nguong de quat bat
    "open_door":0 #tin hieu dong/mo cua
}

last_state = {
    "temp" : 0, "humid": 0, "light" : 0
}

# Nhan du lieu tu Adafruit
def on_message (topic, msg,*args):
    try:
        topic_str = str(topic)
        msg_str = msg.decode() if isinstance(msg, bytes) else str(msg)
        val = int(msg_str)

        if 'Button_fan' in topic_str: state["fan_speed"] = val
        elif 'Button_led' in topic_str: state["led_button"] = val
        elif 'tem_upper' in topic_str: state["tem_upper"] = val
        # elif 'acquaintance' in topic_str: state["open_door"] = val
    except:
        pass

# Task cập nhật cảm biến liên tục
async def task_read_sensors():
    while True:
        try:
            dht20.read_dht20()
            state["temp"] = dht20.dht20_temperature()
            state["humid"] = dht20.dht20_humidity()
            # Đọc cảm biến ánh sáng (scale về 0-100)
            raw_light = PIN_LIGHT_SENSOR.read_analog()
            state["light"] = read_light_level()
        except:
            print("Loi doc cam bien")
        await asyncio.sleep_ms(1000)

# Task điều khiển quạt
async def task_fan():
    fan_is_on = False
    while True:
        if state["fan_speed"] > 0:
            set_fan_speed(50) # Bật thủ công 50%
            fan_is_on = True
        else:
            if state["temp"] >= state["tem_upper"]:
                fan_is_on = True
            elif state["temp"] <= (state["tem_upper"] - 0.5):
                fan_is_on = False
            if fan_is_on:
                set_fan_speed(30) # Tự động bật 30% khi nóng
            else:
                set_fan_speed(0)
        await asyncio.sleep_ms(200)

# Task điều khiển LED
async def task_led():
    dark_count = 0
    bright_count = 0
    is_auto_on = False
    while True:
        if state["led_button"] > 0:
            rgb_led.show(0, (255, 255, 255)) # Bật trắng toàn bộ
        else:
            if state["light"] <= LIGHT_THRESHOLD: # Trời tối
                dark_count += 1
                bright_count = 0
            else:
                bright_count += 1
                dark_count = 0
            if dark_count >= 15:
                is_auto_on = True
                dark_count = 15
            elif bright_count >= 15:
                is_auto_on = False
                bright_count = 15
            
            if is_auto_on:
                rgb_led.show(0, (255, 255, 0))
                # rgb_led.show(2, (255, 255, 0))
            else:
                rgb_led.show(0, (0, 0, 0)) # Tắt hết
        await asyncio.sleep_ms(200)

# Cửa tự động
async def task_door():
    while True:
        if button_a.is_pressed():
            # music.play(music.BA_DING, wait=False)
            # Gửi trạng thái "Mở" lên Adafruit ngay lập tức
            # mqtt.publish('trigger-cam', 1)
            # timeout = 150
            # # Check kết quả của camera AI
            # while state["open_door"] == 0 and timeout > 0:
            #     await asyncio.sleep_ms(100)
            #     timeout -= 1

            state["open_door"] = 1;
            # Bước 1: Mở cửa
            if state["open_door"] == 1:
                set_door_angle(160)
            
                # Bước 2: Chờ 3 giây
                await asyncio.sleep(3)
            
            # else:
            #     print("AI từ chối hoặc hết thời gian chờ (Timeout)!")
            # Tự động đóng cửa
            set_door_angle(0)
            state["door_state"] = 0
            state["last_door_state"] = 0

            # Chờ người dùng thả nút hẳn rồi mới lặp lại (chống bouncing)
            while button_a.is_pressed():
                await asyncio.sleep_ms(100)

        else:
            # Đảm bảo cửa luôn đóng nếu không có ai nhấn nút
            set_door_angle(0)

        await asyncio.sleep_ms(100) # Kiểm tra nút nhấn mỗi 100ms



# Task gửi dữ liệu lên Adafruit khi co su thay doi qua 0.5
async def task_mqtt_publish():
    while True:
        big_change = abs(state["temp"] - last_state["temp"]) > 0.5
        upper = (last_state["temp"] < state["tem_upper"]) and (state["temp"] >= state["tem_upper"]) #vua moi vuot nguong
        lower = (last_state["temp"] >= state["tem_upper"]) and (state["temp"] < state["tem_upper"]) #vua moi duoi nguong
        if big_change or upper or lower :
            mqtt.publish('Temperature', state["temp"])
            last_state["temp"] = state["temp"]
            
        if abs(state["light"] - last_state["light"]) > 10:
            mqtt.publish('Brightness', state["light"])
            last_state["light"] = state["light"]

        if abs(state["humid"] - last_state["humid"]) > 2.0:
            mqtt.publish('Humidity', state["humid"])
            last_state["humid"] = state["humid"]

        # Doi 2s kiem tra lai
        await asyncio.sleep(2)

# Task kiểm tra thông tin về
async def task_mqtt_receive():
    while True:
        mqtt.check_message()
        await asyncio.sleep_ms(20)