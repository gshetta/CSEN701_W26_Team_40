

#include "pico/stdlib.h"


#define LED_PIN       15  
#define BTN_ON_PIN    14  
#define BTN_OFF_PIN   13  

int main() {
    
    stdio_init_all();

    
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_put(LED_PIN, 0); 

   
    gpio_init(BTN_ON_PIN);
    gpio_set_dir(BTN_ON_PIN, GPIO_IN);
    gpio_pull_down(BTN_ON_PIN);

    
    gpio_init(BTN_OFF_PIN);
    gpio_set_dir(BTN_OFF_PIN, GPIO_IN);
    gpio_pull_up(BTN_OFF_PIN);  

    
    while (true) {
        
        if (gpio_get(BTN_ON_PIN) == 1) {
            gpio_put(LED_PIN, 1); 
        }

        
        if (gpio_get(BTN_OFF_PIN) == 0) {
            gpio_put(LED_PIN, 0); 
        }

        
        sleep_ms(10);
    }

    return 0;
}