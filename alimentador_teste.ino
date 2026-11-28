#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>

// ================= CONFIGURAÇÕES DE REDE =================
const char* WIFI_SSID     = "AP01"; // Use rede 2.4 GHz
const char* WIFI_PASSWORD = "Pm7@casa70";

WebServer server(80);

// ========= CAMADA DE HARDWARE (ABSTRAÇÃO DO SERVO) =========
class ComportaRacao {
  private:
    Servo servo;
    const int PINO_SERVO = 13;
    const int PINO_LED   = 2;   // Feedback visual na placa!
    
    // Abstração dos 180° físicos em estados da comporta
    const int ANGULO_FECHADO = 170;
    const int ANGULO_ABERTO  = 90;

    void abrir() {
      digitalWrite(PINO_LED, HIGH); // Acende LED azul enquanto aberta
      servo.write(ANGULO_ABERTO);
      Serial.println("[HARDWARE] Comporta ABERTA (90 graus)");
    }

    void fechar() {
      servo.write(ANGULO_FECHADO);
      digitalWrite(PINO_LED, LOW);  // Apaga LED azul ao fechar
      Serial.println("[HARDWARE] Comporta FECHADA (10 graus)");
    }

  public:
    void inicializar() {
      pinMode(PINO_LED, OUTPUT);
      digitalWrite(PINO_LED, LOW);

      // Frequência padrão de 50Hz e pulsos (500us a 2400us) ideais para o MG995
      servo.setPeriodHertz(50);
      servo.attach(PINO_SERVO, 1000, 2000);
      
      fechar(); // Garante que inicia fechado no boot
    }

    // Operação atômica: abre, aguarda o tempo calculado e fecha
    void despejarPorTempo(unsigned long tempoAbertoMs) {
      abrir();
      delay(tempoAbertoMs); // No código final, trocaremos por millis()
      fechar();
    }
};

ComportaRacao comporta;

// ================= MIDDLEWARE DE CORS =================
void adicionarHeadersCORS() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

// ================= ROTAS DA API =================

// 1. Rota de saúde para saber se o ESP32 está vivo
void handleStatus() {
  adicionarHeadersCORS();
  String json = "{\"status\":\"online\",\"ip\":\"" + WiFi.localIP().toString() + "\"}";
  server.send(200, "application/json", json);
}

// 2. Rota rápida (GET) para você testar direto pelo navegador do celular/PC
void handleTesteGiro() {
  adicionarHeadersCORS();
  Serial.println("[API] Comando GET /teste-giro recebido!");
  
  comporta.despejarPorTempo(7500); // Abre por 1.5 segundo e fecha
  
  server.send(200, "application/json", "{\"ok\":true,\"mensagem\":\"Ciclo de abrir e fechar concluido!\"}");
}

// 3. Rota oficial (POST) alinhada com o contrato do Front-end
void handleFeed() {
  adicionarHeadersCORS();
  Serial.println("[API] Comando POST /api/v1/feed recebido!");
  
  String body = server.arg("plain");
  Serial.println("[PAYLOAD] " + body);

  // Abre por 1 segundo simulando uma porção e fecha automaticamente
  comporta.despejarPorTempo(1000);

  String resposta = "{\"success\":true,\"message\":\"Porcao despejada com sucesso\"}";
  server.send(200, "application/json", resposta);
}

void setup() {
  Serial.begin(115200);
  delay(500);

  comporta.inicializar();

  Serial.print("\nConectando ao Wi-Fi: ");
  Serial.println(WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWi-Fi conectado com sucesso!");
  Serial.print("Acesse no navegador -> http://");
  Serial.println(WiFi.localIP());

  // Registro dos Endpoints
  server.on("/api/v1/status", HTTP_GET, handleStatus);
  server.on("/teste-giro", HTTP_GET, handleTesteGiro);
  
  // Suporte a Preflight (OPTIONS) para o Front-end não tomar erro de CORS
  server.on("/api/v1/feed", HTTP_OPTIONS, []() {
    adicionarHeadersCORS();
    server.send(204);
  });
  server.on("/api/v1/feed", HTTP_POST, handleFeed);

  server.begin();
  Serial.println("Servidor HTTP iniciado!");
}

void loop() {
  server.handleClient();
}