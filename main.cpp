#include "mbed.h"
#include <cstdio>

// Musical note frequencies (Hz)
#define NOTE_C4  262    
#define NOTE_D4  294
#define NOTE_E4  330
#define NOTE_F4  349
#define NOTE_G4  392
#define NOTE_A4  440
#define NOTE_B4  494
#define NOTE_C5  523

// Serial communication setup
BufferedSerial pc(USBTX, USBRX, 115200);

// Analog sensors
AnalogIn TMP(PC_4); // TEMP Sensor pin
AnalogIn LDR(PC_2); // Light Sensor for lid detection
AnalogIn FSR(PA_1); // Force Sensor to detect clothes

// LED indicators
DigitalOut led1(PC_1);  // Green LED: Indicates power/cycle status
DigitalOut led2(PC_0);  // Red LED: Indicates error states

// Digital input buttons
DigitalIn button_power(PC_10); // Power Button
DigitalIn button_cycle(PC_11); // Cycle selection Button
DigitalIn button_run(PD_2); // Run Cycle Button

// Buzzer for audio feedback
PwmOut buzzer(PA_15); 

// RGB LED Outputs
PwmOut red_LED(PB_3);   
PwmOut green_LED(PB_5); 
PwmOut blue_LED(PB_4);  

// 7-segment display setup
BusOut SegDis1(PA_11, PA_12, PB_1, PB_14, PB_15, PB_12, PB_11);
BusOut SegDis2(PA_0, PB_10, PA_9, PA_10, PA_4, PA_6, PA_7);
DigitalOut decimal_point1(PB_2);
DigitalOut decimal_point2(PA_8);

// Display patterns
int startDis[] = {0x5C, 0x54};
int endDis[] = {0x5C, 0x71, 0x71};
int cycleDis[3][2] = {{0x79, 0x39},{0x6D, 0x73},{0x5E, 0x38}};

// Chime tones
const int start_chime[] = {NOTE_C4, NOTE_D4, NOTE_E4, NOTE_G4, NOTE_E4, NOTE_C4};
const int end_chime[] = {NOTE_C5, NOTE_G4, NOTE_E4, NOTE_C4};
const int choosing_chime[] = {NOTE_C4, NOTE_E4, NOTE_G4};
const int running_chime[] = {NOTE_C4, NOTE_E4, NOTE_D4, NOTE_F4};
const int end_cycle_chime[] = {NOTE_E4, NOTE_G4, NOTE_C5, NOTE_B4};
const int error_chime[] = {NOTE_E4, NOTE_C4, NOTE_E4};

// RGB color codes for each wash cycle
float frequency = 300;
float cycle_colors[3][3] = {
    {3.0/255.0, 171.0/255.0, 15.0/255.0},   // Eco Wash: Green
    {3.0/255.0, 0.0/255.0, 209.0/255.0},    // Spin: Blue
    {183.0/255.0, 5.0/255.0, 247.0/255.0}   // Delicate: Purple
};

// Function declarations
void SegDis_init1();
void SegDis_init2();
void init_buttons();
void init_led1();
void init_led2();
void init_rgb();
void set_rgb_color(float r, float g, float b);
void play_start_chime();
void play_end_chime();
void play_choosing_chime();
void play_running_chime();
void play_cycle_end_chime(); 
void play_error_chime();
void display_cycle(int mode);
void run_cycle(int mode);
bool clothes_loaded();

// Main function
int main()
{
    
    init_buttons();
    init_led1();
    init_led2();
    init_rgb();

    // System state variables
    bool powerState = false;
    bool lastPowerButton = false;
    bool lastCycleButton = false;
    bool lastRunButton = false;
    bool cycleChosen = false;
    bool clothes_detected = false;
    int selectedCycle = 1; // 0 = Eco Wash, 1 = Spin, 2 = Delicate



    while (true) {
        // Button state readings
        bool pbtn = button_power.read();  
        bool cbtn = button_cycle.read();
        bool rbtn = button_run.read();

        // Power Button Logic
        if (pbtn && !lastPowerButton) {
            powerState = !powerState;
            led1.write(powerState);

            if (powerState){
                    play_start_chime();
                    SegDis1.write(0x3F);
                    SegDis2.write(0x37);
                    printf("\nPOWER ON  ✅\n");
                    printf("\nChoose a cycle:\n🟢  (EC) Eco Wash\n🔵  (SP) Spin\n🟣  (dL) Delicate\n");
            }
            else{
                play_end_chime(); 
                set_rgb_color(0.0, 0.0, 0.0);
                cycleChosen = false;
                clothes_detected = false;
                selectedCycle = 1;
                SegDis1.write(0x3F);
                printf("\nPOWER OFF  ❌\n");
                // Flash red LED and clear display
                for (int i = 0; i < 2; i++) { 
                    led2.write(true);
                    SegDis2.write(0x71);
                    ThisThread::sleep_for(500ms);
                    led2.write(false);
                    SegDis2.write(0x00);
                    ThisThread::sleep_for(500ms);
                }
                SegDis_init1();
                SegDis_init2();
            }   
        }
        // If system is powered on
        if (powerState){
            // Cycle selection
            if (cbtn && !lastCycleButton) {
                // Require clothes to be loaded
                if (clothes_detected == false){
                    play_error_chime();
                    printf("\n🧺 Please load clothes to continue...\n");
                    printf("⚠️  No clothes detected. Waiting...\n");
                    // Wait until clothes detected
                    while (!clothes_loaded()){
                        led2.write(1);
                        ThisThread::sleep_for(500ms);
                        led2.write(0);
                        ThisThread::sleep_for(500ms);
                }
                printf("✅ Clothes detected! You can now choose a cycle.\n");
                clothes_detected = true;
                }
                // Rotate through cycle options
                selectedCycle = (selectedCycle + 1) % 3; 
                display_cycle(selectedCycle);
                play_choosing_chime();
                // Smooth color transition
                for (float i = 0.0f; i <= 1.0f; i += 0.01f) {
                    set_rgb_color(cycle_colors[selectedCycle][0] * i,
                    cycle_colors[selectedCycle][1] * i,
                    cycle_colors[selectedCycle][2] * i);
                    ThisThread::sleep_for(10ms);
                }
                set_rgb_color(cycle_colors[selectedCycle][0], cycle_colors[selectedCycle][1], cycle_colors[selectedCycle][2]);
                cycleChosen = true;  
            }
            // Start the selected cycle
            if (rbtn && !lastRunButton) {
                float voltage = TMP.read() * 3.3f;    
                float tempC = voltage * 100.0f;
                float lightLevel = LDR.read();      
                if (cycleChosen == false) {
                    play_error_chime();
                    printf("\n ⚠️  Please choose a cycle before running!\n");
                    for (int i = 0; i < 2; i++) {
                        led2.write(true);
                        ThisThread::sleep_for(500ms);
                        led2.write(false);
                        ThisThread::sleep_for(500ms);
                        }
                }
                else {
                    // Temperature check
                    if (tempC < 25.0f) {
                        play_error_chime();
                        printf("\n ⚠️  Temperature too low! Cannot run.\n");
                        for (int i = 0; i < 2; i++) {
                        led2.write(true);
                        ThisThread::sleep_for(500ms);
                        led2.write(false);
                        ThisThread::sleep_for(500ms);
                        }
                    }
                    // Lid open check
                    else if (lightLevel > 0.7f) {
                        play_error_chime();
                        printf("\n ⚠️  Lid is open. Please close it to continue.\n");
                        while (LDR.read() > 0.7f) {
                            led2.write(true);
                            ThisThread::sleep_for(500ms);
                            led2.write(false);
                            ThisThread::sleep_for(500ms);
                        }
                        printf("\n ✅  Lid Closed! Starting Cycle......\n");
                        play_running_chime();
                        run_cycle(selectedCycle);
                        cycleChosen = false;
                    }
                    else {
                        play_running_chime();
                        run_cycle(selectedCycle);
                        cycleChosen = false;
                    }
                }
            }
            lastPowerButton = pbtn;
            lastCycleButton = cbtn;
            lastRunButton = rbtn;
            ThisThread::sleep_for(50ms);
        }       
    }
}
        

// Sensor check function for FSR 
bool clothes_loaded() {
    float fsr_value = FSR.read();  
    return fsr_value > 0.5f;       
    }   

// Initialization functions
void init_buttons(){
    button_power.mode(PullNone);
    button_cycle.mode(PullNone);
    button_run.mode(PullNone); 
}

void init_led1(){
    led1.write(0);   
}
void init_led2() {
    led2.write(0);  
}
// Initializes RGB LED and sets PWM frequency
void init_rgb(){
    red_LED.write(0.0);                 
    green_LED.write(0.0); 
    blue_LED.write(0.0);
        
    red_LED.period(1/frequency);       
    green_LED.period(1/frequency); 
    blue_LED.period(1/frequency);
}

// RGB LED control
void set_rgb_color(float r, float g, float b) {
    red_LED.write(r);
    green_LED.write(g);
    blue_LED.write(b);
}

void play_start_chime(){
    for(int i = 0; i < 6; i++){
        buzzer.period_us((float) 1000000.0f/ start_chime[i]);    
        buzzer.pulsewidth_us(buzzer.read_period_us()/2);            
        ThisThread::sleep_for(400ms);                               
        buzzer.pulsewidth_us(0);    
        ThisThread::sleep_for(50ms);
    }
}

void play_end_chime(){
    for (int i = 0; i < 4; i++) {
        buzzer.period_us((float) 1000000.0f/ end_chime[i]);     
        buzzer.pulsewidth_us(buzzer.read_period_us()/2);             
        ThisThread::sleep_for(400ms);                               
        buzzer.pulsewidth_us(0);    
        ThisThread::sleep_for(50ms);
    }
}

void play_choosing_chime() {
    for (int i = 0; i < 3; i++) {
        buzzer.period_us((float)1000000.0f / choosing_chime[i]);
        buzzer.pulsewidth_us(buzzer.read_period_us() / 2);
        ThisThread::sleep_for(200ms);
        buzzer.pulsewidth_us(0);
        ThisThread::sleep_for(50ms);
    }
}

void play_running_chime() {
    for (int i = 0; i < 4; i++) {
        buzzer.period_us((float)1000000.0f / running_chime[i]);
        buzzer.pulsewidth_us(buzzer.read_period_us() / 2);
        ThisThread::sleep_for(200ms);
        buzzer.pulsewidth_us(0);
        ThisThread::sleep_for(50ms);
    }
}

void play_cycle_end_chime() {
    for (int i = 0; i < 4; i++) {
        buzzer.period_us((float)1000000.0f / end_cycle_chime[i]);
        buzzer.pulsewidth_us(buzzer.read_period_us() / 2);
        ThisThread::sleep_for(300ms);
        buzzer.pulsewidth_us(0);
        ThisThread::sleep_for(80ms);
    }
}

void play_error_chime() {
    for (int i = 0; i < 3; i++) {
        buzzer.period_us((float)1000000.0f / error_chime[i]);
        buzzer.pulsewidth_us(buzzer.read_period_us() / 2);
        ThisThread::sleep_for(200ms);
        buzzer.pulsewidth_us(0);
        ThisThread::sleep_for(80ms);
    }
}

void SegDis_init1(){
    SegDis1.write(0x00); //turn off the display by setting all segments to '0'
    ThisThread::sleep_for(200ms);
}

void SegDis_init2(){
    SegDis2.write(0x00); //turn off the display by setting all segments to '0'
    ThisThread::sleep_for(200ms);
}

void display_cycle(int mode) {
    SegDis1.write(cycleDis[mode][0]);
    SegDis2.write(cycleDis[mode][1]);  
}

// Runs the selected wash cycle with timing and display progress
void run_cycle(int mode) {
    const int segments[7] = {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40};
    int seg1_state = 0x00;
    int seg2_state = 0x00;
    float voltage = TMP.read() * 3.3f;    
    float tempC = voltage * 100.0f;       
    float lightLevel = LDR.read();
    if (mode == 0){
        printf("_______________________________________\n");
         printf("\n • Selected Cycle: Eco Wash (EC)\n");
         printf("\n • Current Temperature: %.2f °C\n", tempC);
         printf("\n • Light Level: %.2f\n", lightLevel);
         printf("_______________________________________\n");
         printf("\n ✅  Cycle Started!\n(Approximate Completion Time: 5 seconds)\n");
         set_rgb_color(cycle_colors[mode][0], cycle_colors[mode][1], cycle_colors[mode][2]);

        // First light up SegDis1 cumulatively
        for (int i = 0; i < 7; i++) {
        seg1_state |= segments[i];
        SegDis1.write(seg1_state);
        SegDis2.write(seg2_state);
        ThisThread::sleep_for(357ms);
    }
        // Then light up SegDis2 cumulatively
        for (int i = 0; i < 7; i++) {
            seg2_state |= segments[i];
            SegDis1.write(seg1_state);
            SegDis2.write(seg2_state);
            ThisThread::sleep_for(357ms);
        }
    }
    else if (mode == 1){
        printf("_______________________________________\n");
        printf("\n • Selected Cycle: Spin (SP)\n");
        printf("\n • Current Temperature: %.2f °C\n", tempC);
        printf("\n • Light Level: %.2f\n", lightLevel);
        printf("_______________________________________\n");
        printf("\n ✅  Cycle Started\n(Approximate Completion Time: 10 seconds)\n");
        set_rgb_color(cycle_colors[mode][0], cycle_colors[mode][1], cycle_colors[mode][2]);

        
        for (int i = 0; i < 7; i++) {
        seg1_state |= segments[i];
        SegDis1.write(seg1_state);
        SegDis2.write(seg2_state);
        ThisThread::sleep_for(714ms);
    }
        
        for (int i = 0; i < 7; i++) {
        seg2_state |= segments[i];
        SegDis1.write(seg1_state);
        SegDis2.write(seg2_state);
        ThisThread::sleep_for(714ms);
    }
    }
    else{
        printf("\n_____________________________________\n");
        printf("\n • Selected Cycle: Delicate (dL)\n");
        printf("\n • Current Temperature: %.2f °C\n", tempC);
        printf("\n • Light Level: %.2f\n", lightLevel);
        printf("_______________________________________\n");
        printf("\n ✅  Cycle Started!\n(Approximate Completion Time: 15 seconds)\n");
        set_rgb_color(cycle_colors[mode][0], cycle_colors[mode][1], cycle_colors[mode][2]);
        
        for (int i = 0; i < 7; i++) {
        seg1_state |= segments[i];
        SegDis1.write(seg1_state);
        SegDis2.write(seg2_state);
        ThisThread::sleep_for(1070ms);
        }
        
        for (int i = 0; i < 7; i++) {
        seg2_state |= segments[i];
        SegDis1.write(seg1_state);
        SegDis2.write(seg2_state);
        ThisThread::sleep_for(1070ms);
    }        
    }
    // Hold the full display on for a moment
    ThisThread::sleep_for(500ms);
    // Clear both displays
    SegDis1.write(0x00);
    SegDis2.write(0x00);

    printf("\n ✅  Cycle Complete!\n");
    play_cycle_end_chime();
    for (int i = 0; i < 2; i++) {
        led1.write(true);
        ThisThread::sleep_for(500ms);
        led1.write(false);
        ThisThread::sleep_for(500ms);
    }
    led1.write(true);
    printf("\nChoose a cycle:\n🟢  (EC) Eco Wash\n🔵  (SP) Spin\n🟣  (dL) Delicate\n");
    SegDis1.write(0x3F);
    SegDis2.write(0x37);
    set_rgb_color(0.0, 0.0, 0.0);
}