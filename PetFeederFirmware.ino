#include "Config.h"
#include "Models.h"
#include "StorageService.h"
#include "TimeService.h"
#include "ComportaServo.h"
#include "DispenserService.h"

StorageService storageService;
TimeService timeService;
ComportaServo comportaServo;
DispenserService dispenserService(comportaServo, storageService, timeService);

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n[Boot] Inicializando nucleo do PetFeeder...");

  storageService.begin();
  dispenserService.begin();

  const Calibration& cal = dispenserService.getCalibration();
  Serial.printf("[Boot] Pronto! Vazao=%.1f g/s | Aberto=%d | Fechado=%d | Jiggle=%s\n",
                cal.gramsPerSecond, cal.openAngle, cal.closeAngle,
                cal.antiJamJiggle ? "ON" : "OFF");
  Serial.println("[Teste] Digite a quantidade em gramas (5 a 200) no Serial Monitor:");
}

void loop() {
  dispenserService.update();

  if (Serial.available() > 0) {
    int grams = Serial.parseInt();
    while (Serial.available() > 0) Serial.read(); // Limpa quebra de linha

    if (grams > 0) {
      unsigned long durationMs = 0;
      DispenseResult res = dispenserService.startDispense(grams, "MANUAL", durationMs);

      if (res == DispenseResult::OK) {
        Serial.printf("[Dispenser] Liberando %d g (%lu ms)...\n", grams, durationMs);
      } else if (res == DispenseResult::BUSY) {
        Serial.println("[Erro] DISPENSER_BUSY: aguarde o ciclo atual terminar.");
      } else {
        Serial.println("[Erro] INVALID_GRAMS_AMOUNT: use entre 5 e 200 g.");
      }
    }
  }
}