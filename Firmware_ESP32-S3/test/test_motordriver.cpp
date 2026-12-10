#include <unity.h>

// ==========================================
// 1. MOCKS DE HARDWARE (Simulando o Arduino no PC)
// ==========================================
unsigned long mock_millis_value = 0;
unsigned long millis() { return mock_millis_value; }

// Variáveis para interceptar e monitorar o que o código envia para os pinos
int last_pwm_val = -1;
int last_in1_state = -1;
int last_in2_state = -1;

#define HIGH 1
#define LOW 0

void analogWrite(int pin, int val) { last_pwm_val = val; }
void digitalWrite(int pin, int val) {
    if (pin == 5) last_in1_state = val;
    if (pin == 6) last_in2_state = val;
}

int constrain(int val, int min, int max) {
    if (val < min) return min;
    if (val > max) return max;
    return val;
}

int abs(int val) { return val < 0 ? -val : val; }

// ==========================================
// 2. VARIÁVEIS E FUNÇÃO DO SEU CÓDIGO (XY-160D)
// ==========================================
int velAtual[1] = {0};
bool isBraking[1] = {false};
unsigned long brakeEndTime[1] = {0};
const int TEMPO_FREIO_MS = 1000; // 1 segundo de segurança

void controlarMotor(int index, int pinPWM, int pinoIN1, int pinoIN2, int velocidadeAlvo) {
  velocidadeAlvo = constrain(velocidadeAlvo, -255, 255);
  
  int dirAtual = (velAtual[index] > 0) ? 1 : ((velAtual[index] < 0) ? -1 : 0);
  int dirAlvo  = (velocidadeAlvo > 0) ? 1 : ((velocidadeAlvo < 0) ? -1 : 0);

  if (isBraking[index]) {
    if (millis() < brakeEndTime[index]) {
      analogWrite(pinPWM, 0); 
      digitalWrite(pinoIN1, LOW);
      digitalWrite(pinoIN2, LOW);
      return; 
    } else {
      isBraking[index] = false; 
    }
  }

  if (dirAtual != dirAlvo && dirAtual != 0 && dirAlvo != 0) {
    isBraking[index] = true;
    brakeEndTime[index] = millis() + TEMPO_FREIO_MS; 
    
    analogWrite(pinPWM, 0); 
    digitalWrite(pinoIN1, LOW);
    digitalWrite(pinoIN2, LOW);
    velAtual[index] = 0;
    return;
  }

  if (velocidadeAlvo > 0) {
    digitalWrite(pinoIN1, HIGH);
    digitalWrite(pinoIN2, LOW);
    analogWrite(pinPWM, velocidadeAlvo);
  } else if (velocidadeAlvo < 0) {
    digitalWrite(pinoIN1, LOW);
    digitalWrite(pinoIN2, HIGH);
    analogWrite(pinPWM, abs(velocidadeAlvo));
  } else {
    digitalWrite(pinoIN1, LOW);
    digitalWrite(pinoIN2, LOW);
    analogWrite(pinPWM, 0);
  }

  velAtual[index] = velocidadeAlvo;
}

// ==========================================
// 3. SUÍTE DE TESTES UNITÁRIOS
// ==========================================
void setUp(void) {
    // Essa função roda ANTES de cada teste para limpar o estado
    velAtual[0] = 0;
    isBraking[0] = false;
    brakeEndTime[0] = 0;
    mock_millis_value = 0;
    last_pwm_val = -1;
    last_in1_state = -1;
    last_in2_state = -1;
}

void test_movimento_basico_frente() {
    // Manda acelerar para frente (PWM: Pino 4, IN1: Pino 5, IN2: Pino 6)
    controlarMotor(0, 4, 5, 6, 200);
    
    // Verifica se os níveis lógicos do XY-160D estão perfeitos
    TEST_ASSERT_EQUAL(HIGH, last_in1_state);
    TEST_ASSERT_EQUAL(LOW, last_in2_state);
    TEST_ASSERT_EQUAL(200, last_pwm_val);
}

void test_bloqueio_por_inversao_brusca() {
    // 1. Piloto acelera para frente
    controlarMotor(0, 4, 5, 6, 200);
    
    // 2. Piloto joga o manche subitamente para trás (Reversão)
    controlarMotor(0, 4, 5, 6, -200);
    
    // 3. O Software DEVE desarmar a ponte H (Tudo LOW, PWM 0) e ativar o timer
    TEST_ASSERT_EQUAL(LOW, last_in1_state);
    TEST_ASSERT_EQUAL(LOW, last_in2_state);
    TEST_ASSERT_EQUAL(0, last_pwm_val);
    TEST_ASSERT_TRUE(isBraking[0]);
    TEST_ASSERT_EQUAL(1000, brakeEndTime[0]); // Tempo marcado para o futuro
}

void test_recusa_de_comando_durante_freio() {
    controlarMotor(0, 4, 5, 6, 200); // Vai pra frente
    controlarMotor(0, 4, 5, 6, -200); // Dá Ré brusca (Ativa freio)
    
    // O tempo passa apenas 500ms (Ainda dentro do tempo de segurança)
    mock_millis_value = 500;
    controlarMotor(0, 4, 5, 6, -200); // Insiste na Ré
    
    // O Driver ainda DEVE permanecer cortado
    TEST_ASSERT_EQUAL(0, last_pwm_val);
    TEST_ASSERT_TRUE(isBraking[0]);
    
    // O tempo passa para 1001ms (Segurança concluída)
    mock_millis_value = 1001;
    controlarMotor(0, 4, 5, 6, -200); // Envia o comando novamente
    
    // Agora o software DEVE acatar o giro reverso
    TEST_ASSERT_FALSE(isBraking[0]);
    TEST_ASSERT_EQUAL(LOW, last_in1_state);
    TEST_ASSERT_EQUAL(HIGH, last_in2_state);
    TEST_ASSERT_EQUAL(200, last_pwm_val);
}

// ==========================================
// ORQUESTRADOR
// ==========================================
int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_movimento_basico_frente);
    RUN_TEST(test_bloqueio_por_inversao_brusca);
    RUN_TEST(test_recusa_de_comando_durante_freio);
    return UNITY_END();
}