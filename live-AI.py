import firebase_admin
from firebase_admin import credentials, db
import time
from datetime import datetime

# اتصال بـ Firebase
cred = credentials.Certificate("smart-farm-3531a-firebase-adminsdk-fbsvc-873a037546.json")
firebase_admin.initialize_app(cred, {
    'databaseURL': 'https://smart-farm-3531a-default-rtdb.firebaseio.com'
})

def get_ai_model():
    model = db.reference('/AI_Model').get()
    if not model:
        return {'threshold_dry': 40, 'threshold_wet': 75, 'limit_light': 30}
    return model

def make_decision(soil, temp, hum, light, model):
    threshold_dry = model.get('threshold_dry', 40)
    threshold_wet = model.get('threshold_wet', 75)
    limit_light   = model.get('limit_light',   30)

    if soil > threshold_wet:
        return "OFF", "Soil is wet enough"
    elif soil < threshold_dry:
        return "ON", "Soil is dry, needs water"
    elif light < limit_light:
        return "OFF", "Too dark, night time"
    elif temp > 38:
        return "OFF", "Too hot, avoid watering"
    else:
        return "OFF", "Conditions are normal"

def run_controller():
    print("=== AI Controller Started ===")
    print("Reading data every 10 seconds...\n")
    
    while True:
        try:
            readings_ref = db.reference('/SensorReadings')
            all_data = readings_ref.order_by_key().limit_to_last(1).get()
            
            if not all_data:
                print("No sensor data found!")
                time.sleep(10)
                continue
            
            latest = list(all_data.values())[0]
            soil  = latest.get('soil',  0)
            temp  = latest.get('temp',  0)
            hum   = latest.get('hum',   0)
            light = latest.get('light', 0)
            
            model = get_ai_model()
            
            decision, reason = make_decision(soil, temp, hum, light, model)
            
            print(f"[{datetime.now().strftime('%H:%M:%S')}]")
            print(f"  Soil: {soil}% | Temp: {temp}°C | Hum: {hum}% | Light: {light}%")
            print(f"  Thresholds → DRY: {model.get('threshold_dry')}% | WET: {model.get('threshold_wet')}% | LIGHT: {model.get('limit_light')}%")
            print(f"  Decision: PUMP {decision} → {reason}\n")
            
            db.reference('/AI_Command').set({
                'pump':      decision,
                'reason':    reason,
                'timestamp': datetime.now().strftime("%Y-%m-%d %H:%M:%S")
            })
            
            time.sleep(10)  # كل 10 ثواني
            
        except Exception as e:
            print(f"Error: {e}")
            time.sleep(5)

run_controller()