#include <unity.h>

// ==========================================
// MOCK DA FUNÇÃO DE MAPEAMENTO DO ARDUINO
// (Como estamos no PC, recriamos a matemática do map)
// ==========================================
long map_mock(long x, long in_min, long in_max, long out_min, long out_max) {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

// ==========================================
// A LÓGICA QUE QUEREMOS TESTAR
// ==========================================
int processarCanal(int rawValue) {
    // Limites de segurança para pulsos inválidos
    if (rawValue < 900 || rawValue > 2100) return 0;
    
    // Deadband seguro (1450 a 1550) para evitar que o robô ande sozinho
    if (rawValue >= 1450 && rawValue <= 1550) return 0;
    
    // Mapeia linearmente a faixa válida
    return map_mock(rawValue, 1000, 2000, -255, 255);
}

// ==========================================
// CASOS DE TESTE (TEST SUITE)
// ==========================================
void test_zona_morta_centro(void) {
    // Testa se os valores no centro do joystick resultam em motor parado (0)
    TEST_ASSERT_EQUAL(0, processarCanal(1500)); // Centro exato
    TEST_ASSERT_EQUAL(0, processarCanal(1460)); // Dentro da margem inferior
    TEST_ASSERT_EQUAL(0, processarCanal(1540)); // Dentro da margem superior
}

void test_mapeamento_extremos(void) {
    // Testa se empurrar o joystick ao máximo gera potência máxima
    TEST_ASSERT_EQUAL(255, processarCanal(2000));  // Máximo Frente
    TEST_ASSERT_EQUAL(-255, processarCanal(1000)); // Máximo Trás
}

void test_limites_failsafe(void) {
    // Testa se o sistema corta os motores se o rádio mandar valores absurdos
    TEST_ASSERT_EQUAL(0, processarCanal(500));  // Abaixo do limite aceitável
    TEST_ASSERT_EQUAL(0, processarCanal(2500)); // Acima do limite aceitável
}

// ==========================================
// ORQUESTRADOR DO UNITY (No PC, usamos int main)
// ==========================================
int main(int argc, char **argv) {
    UNITY_BEGIN(); // Inicializa o framework Unity

    // Roda os testes
    RUN_TEST(test_zona_morta_centro);
    RUN_TEST(test_mapeamento_extremos);
    RUN_TEST(test_limites_failsafe);

    return UNITY_END(); // Finaliza e envia o relatório para o terminal
}