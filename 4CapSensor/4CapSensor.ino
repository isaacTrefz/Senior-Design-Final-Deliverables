#include "driver/pcnt.h"
#include <sys/time.h> // Added for RTC timestamping

// ------------------- CONFIGURATION -------------------
#define PULSE_INPUT_PIN_1 23  
#define PULSE_INPUT_PIN_2 22  
#define PULSE_INPUT_PIN_3 21  
#define PULSE_INPUT_PIN_4 19  // Added 4th sensor pin

#define PCNT_UNIT_A PCNT_UNIT_0 
#define PCNT_UNIT_B PCNT_UNIT_1 
#define PCNT_UNIT_C PCNT_UNIT_2 
#define PCNT_UNIT_D PCNT_UNIT_3 // Added 4th PCNT unit

// Component Values
const float R1 = 1000000.0;
const float R2 = 1000000.0;
const float R_TOTAL = R1 + (2.0 * R2);
// 3,000,000 Ohms

// Sampling Settings
const unsigned long SAMPLE_WINDOW_MS = 20;

// ------------------- MATH CONVERSION -------------------
// Converts raw pulse counts over the sample window into picoFarads
float calculate_pF(int16_t count) {
  if (count <= 0) {
    return 0.0;
    // Prevent division by zero if no pulses are detected
  }
  
  // 1. Calculate Frequency (Hz)
  // frequency = pulses * (1000 ms / sample_window)
  float frequency = count * (1000.0 / SAMPLE_WINDOW_MS);

  // 2. Calculate Capacitance in Farads
  // C = 1.44 / (frequency * R_TOTAL)
  float capacitance_F = 1.44 / (frequency * R_TOTAL);

  // 3. Convert Farads to picoFarads
  float capacitance_pF = capacitance_F * 1000000000000.0; // 1e12
  
  return capacitance_pF;
}

// ------------------- SETUP FUNCTION -------------------
void init_pcnt(pcnt_unit_t unit, int pin) {
  pcnt_config_t pcnt_config = {
    .pulse_gpio_num = pin,
    .ctrl_gpio_num = PCNT_PIN_NOT_USED, 
    .lctrl_mode = PCNT_MODE_KEEP,       
    .hctrl_mode = PCNT_MODE_KEEP,       
    .pos_mode = PCNT_COUNT_INC,         
    .neg_mode = PCNT_COUNT_DIS,         
    .counter_h_lim = 32767,           
    .counter_l_lim = -32768,
    .unit = unit,
    .channel = PCNT_CHANNEL_0,
  };
  pcnt_unit_config(&pcnt_config);
  pcnt_set_filter_value(unit, 100);     
  pcnt_filter_enable(unit);
  
  pcnt_counter_pause(unit);
  pcnt_counter_clear(unit);
}

void setup() {
  Serial.begin(115200);

  // --- Initialize RTC at 0 ---
  struct timeval tv;
  tv.tv_sec = 0;
  tv.tv_usec = 0;
  settimeofday(&tv, NULL);
  
  init_pcnt(PCNT_UNIT_A, PULSE_INPUT_PIN_1);
  init_pcnt(PCNT_UNIT_B, PULSE_INPUT_PIN_2);
  init_pcnt(PCNT_UNIT_C, PULSE_INPUT_PIN_3);
  init_pcnt(PCNT_UNIT_D, PULSE_INPUT_PIN_4);
  // Initialize 4th sensor

  Serial.println("4x Capacitance Meter (pF Output) Started...");
}

// ------------------- MAIN LOOP -------------------
void loop() {
  int16_t count_1 = 0, count_2 = 0, count_3 = 0, count_4 = 0;

  // Clear and Start
  pcnt_counter_clear(PCNT_UNIT_A);
  pcnt_counter_clear(PCNT_UNIT_B);
  pcnt_counter_clear(PCNT_UNIT_C);
  pcnt_counter_clear(PCNT_UNIT_D); // Clear 4th unit

  pcnt_counter_resume(PCNT_UNIT_A);
  pcnt_counter_resume(PCNT_UNIT_B);
  pcnt_counter_resume(PCNT_UNIT_C);
  pcnt_counter_resume(PCNT_UNIT_D); // Resume 4th unit

  // Wait for the sample window
  delay(SAMPLE_WINDOW_MS);

  // Pause and Read
  pcnt_counter_pause(PCNT_UNIT_A);
  pcnt_counter_pause(PCNT_UNIT_B);
  pcnt_counter_pause(PCNT_UNIT_C);
  pcnt_counter_pause(PCNT_UNIT_D); // Pause 4th unit

  pcnt_get_counter_value(PCNT_UNIT_A, &count_1);
  pcnt_get_counter_value(PCNT_UNIT_B, &count_2);
  pcnt_get_counter_value(PCNT_UNIT_C, &count_3);
  pcnt_get_counter_value(PCNT_UNIT_D, &count_4); // Read 4th unit

  // Convert to pF
  float pF_1 = calculate_pF(count_1);
  float pF_2 = calculate_pF(count_2);
  float pF_3 = calculate_pF(count_3);
  float pF_4 = calculate_pF(count_4); // Convert 4th unit

  // Get current RTC timestamp
  struct timeval tv_now;
  gettimeofday(&tv_now, NULL);
  double timestamp_sec = tv_now.tv_sec + (tv_now.tv_usec / 1000000.0);

  // Print results
  Serial.print(timestamp_sec, 3); Serial.print(", ");
  Serial.print(pF_1, 2); Serial.print(", ");
  Serial.print(pF_2, 2); Serial.print(", ");
  Serial.print(pF_3, 2); Serial.print(", ");
  Serial.println(pF_4, 2);


  // Adjusted delay to hit 20 Hz (20ms window + 30ms delay = 50ms loop)
  delay(30); 
}