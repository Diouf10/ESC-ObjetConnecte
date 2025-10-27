#include <stdio.h>
#include "led.h"
#include "push_button.h"
#include "buzzer.h"
#include "pir_sensor.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#define SEQ_LEN 4
#define LED_VERTE GPIO_NUM_2
#define LED_ROUGE GPIO_NUM_4

static const char *TAG = "ESCAPE_ROOM";

int codeSecret[SEQ_LEN] = {1, 3, 2, 4};
int tentative[SEQ_LEN];
int index_seq = 0;

void app_main(void) {
    ESP_LOGI(TAG, "Initialisation du système...");

    gpio_num_t btns[4] = {12, 13, 14, 15};
    buttons_init(btns, 4);

    gpio_reset_pin(LED_VERTE);
    gpio_set_direction(LED_VERTE, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_VERTE, 0);

    gpio_reset_pin(LED_ROUGE);
    gpio_set_direction(LED_ROUGE, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_ROUGE, 0);

    buzzer_init(GPIO_NUM_5);
    pir_init(GPIO_NUM_23);

    ESP_LOGI(TAG, "Système prêt. En attente de détection PIR...");

    int lastPirState = 0;
    bool pir_disabled = false;
    bool active_play = false; // le jeu démarre après détection PIR
    TickType_t pir_disabled_start = 0;

    // ---- Boule de jeu ---- 
    while (1) {
        // Vérifie si le cooldown PIR est terminé
        if (pir_disabled && (xTaskGetTickCount() - pir_disabled_start) >= pdMS_TO_TICKS(300000)) { // Représente 5 minutes
            pir_disabled = false;
            ESP_LOGI(TAG, "Le capteur PIR est réactivé.");
        }

        int pirState = 0;
        if (!pir_disabled) {
            int pirNow = pir_detected();
            vTaskDelay(pdMS_TO_TICKS(200));
            int pirConfirm = pir_detected();

            if (pirNow == 1 && pirConfirm == 1 && lastPirState == 0) {
                ESP_LOGI(TAG, "PIR détecte un joueur devant le système !");
                gpio_set_level(LED_VERTE, 1);
                buzzer_beep_short();
                vTaskDelay(pdMS_TO_TICKS(300));
                gpio_set_level(LED_VERTE, 0);
                ESP_LOGI(TAG, "Système activé. En attente d'une entrée de code...");

                active_play = true; // jeux est actif

                pir_disabled = true; // on Disable la detection
                pir_disabled_start = xTaskGetTickCount();
                ESP_LOGI(TAG, "PIR désactivé pour 5 minutes.");
            }

            pirState = pirNow;
            lastPirState = pirNow;
        }

        // --- Partie logique du jeu : activée SEULEMENT après le PIR ---
        if (active_play) {
            int b = read_button();
            if (b != -1) {
                ESP_LOGI(TAG, "Bouton %d pressé", b);
                tentative[index_seq] = b;
                index_seq++;

                buzzer_beep_short();

                if (index_seq == SEQ_LEN) {
                    ESP_LOGI(TAG, "Séquence complète entrée, vérification...");
                    int correct = 1;
                    for (int i = 0; i < SEQ_LEN; i++) {
                        ESP_LOGI(TAG, "Tentative[%d] = %d, CodeSecret[%d] = %d", 
                                 i, tentative[i], i, codeSecret[i]);
                        if (tentative[i] != codeSecret[i]) {
                            correct = 0;
                            ESP_LOGW(TAG, "Erreur à la position %d : attendu %d, reçu %d",
                                     i, codeSecret[i], tentative[i]);
                            break;
                        }
                    }

                    if (correct) {
                        ESP_LOGI(TAG, "Succès ! Séquence correcte.");
                        gpio_set_level(LED_VERTE, 1);
                        buzzer_play_victory();
                        vTaskDelay(pdMS_TO_TICKS(3000));
                        gpio_set_level(LED_VERTE, 0);
                    } else {
                        ESP_LOGE(TAG, "Échec ! Séquence incorrecte.");
                        gpio_set_level(LED_ROUGE, 1);
                        buzzer_beep_long();
                        vTaskDelay(pdMS_TO_TICKS(500));
                        gpio_set_level(LED_ROUGE, 0);
                    }

                    index_seq = 0;
                    ESP_LOGI(TAG, "Réinitialisation de la séquence, prêt pour un nouvel essai.");
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
