// ============================================================================
// lcd_colega.cpp — Código do LCD 16x2 GDM1602B do colega.
// LCD não montado (não consta no esquemático) — mantido comentado por decisão do usuário
// Nada deste arquivo é compilado. Para reativar: confirmar o hardware, tirar
// os comentários e chamar setupDisplay() sem delay() (proibido com FreeRTOS).
// ============================================================================

// LCD não montado (não consta no esquemático) — mantido comentado por decisão do usuário
// #include <LiquidCrystal.h>

// LCD não montado (não consta no esquemático) — mantido comentado por decisão do usuário
// // Pinos do Display LCD 16x2 GDM1602B (Modo 8 bits)
// const uint8_t LCD_RS = 43, LCD_RW = 41, LCD_E = 39;
// const uint8_t LCD_DB0 = 37, LCD_DB1 = 35, LCD_DB2 = 33, LCD_DB3 = 31;
// const uint8_t LCD_DB4 = 29, LCD_DB5 = 27, LCD_DB6 = 25, LCD_DB7 = 23;
// const uint8_t LCD_V0  = 45, LCD_VDD = 47, LCD_VSS = 49;
// const uint8_t LCD_A   = 51, LCD_K   = 53;

// LCD não montado (não consta no esquemático) — mantido comentado por decisão do usuário
// LiquidCrystal lcd(LCD_RS, LCD_RW, LCD_E,
//                   LCD_DB0, LCD_DB1, LCD_DB2, LCD_DB3,
//                   LCD_DB4, LCD_DB5, LCD_DB6, LCD_DB7);

// LCD não montado (não consta no esquemático) — mantido comentado por decisão do usuário
// void setupDisplay() {
//     pinMode(LCD_VDD, OUTPUT); digitalWrite(LCD_VDD, HIGH);
//     pinMode(LCD_VSS, OUTPUT); digitalWrite(LCD_VSS, LOW);
//     pinMode(LCD_A, OUTPUT);   digitalWrite(LCD_A, HIGH); // Backlight
//     pinMode(LCD_K, OUTPUT);   digitalWrite(LCD_K, LOW);
//     pinMode(LCD_V0, OUTPUT);  analogWrite(LCD_V0, 30);   // Contraste V0
//     lcd.begin(16, 2);
//     lcd.clear();
//     lcd.print(F("EVSE MODO 3 MEGA"));
//     lcd.setCursor(0, 1);
//     delay(1500);
// }
