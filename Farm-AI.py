import firebase_admin
from firebase_admin import credentials, db
from datetime import datetime

# اتصال بـ Firebase
cred = credentials.Certificate("smart-farm-3531a-firebase-adminsdk-fbsvc-873a037546.json")
firebase_admin.initialize_app(cred, {
    'databaseURL': 'https://smart-farm-3531a-default-rtdb.firebaseio.com'
})

def analyze_and_train():
    print("=== AI Training Started ===")
    
    ref = db.reference('/SensorReadings')
    data = ref.get()
    
    if not data:
        print("No data found in Firebase!")
        return
    
    readings = list(data.values())
    print(f"Found {len(readings)} readings")
    
    total       = len(readings)
    soil_values  = [r['soil']  for r in readings if 'soil'  in r]
    temp_values  = [r['temp']  for r in readings if 'temp'  in r]
    hum_values   = [r['hum']   for r in readings if 'hum'   in r]
    light_values = [r['light'] for r in readings if 'light' in r]
    
    avg_soil  = sum(soil_values)  / len(soil_values)
    avg_temp  = sum(temp_values)  / len(temp_values)
    avg_hum   = sum(hum_values)   / len(hum_values)
    avg_light = sum(light_values) / len(light_values) if light_values else 50

    # حساب العتبات
    threshold_dry = avg_soil  * 0.8
    threshold_wet = avg_soil  * 1.2
    limit_temp    = avg_temp  + 2
    limit_light   = avg_light * 0.6  # لو الضوء أقل من 60% من المتوسط = ليل = لا تسقي

    print(f"\n=== AI Results ===")
    print(f"Average Soil:   {avg_soil:.1f}%")
    print(f"Average Temp:   {avg_temp:.1f}°C")
    print(f"Average Hum:    {avg_hum:.1f}%")
    print(f"Average Light:  {avg_light:.1f}%")
    print(f"DRY threshold:  {threshold_dry:.1f}%")
    print(f"WET threshold:  {threshold_wet:.1f}%")
    print(f"TEMP limit:     {limit_temp:.1f}°C")
    print(f"LIGHT limit:    {limit_light:.1f}%")

    ai_ref = db.reference('/AI_Model')
    ai_ref.set({
        'threshold_dry': round(threshold_dry, 1),
        'threshold_wet': round(threshold_wet, 1),
        'limit_temp':    round(limit_temp,    1),
        'limit_light':   round(limit_light,   1),
        'avg_soil':      round(avg_soil,      1),
        'avg_temp':      round(avg_temp,      1),
        'avg_hum':       round(avg_hum,       1),
        'avg_light':     round(avg_light,     1),
        'total_readings': total,
        'last_trained':  datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    })

    print("\n✅ AI Model saved to Firebase!")
    return threshold_dry, threshold_wet, limit_temp, limit_light

analyze_and_train()