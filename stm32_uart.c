/* Porting example for STM32 Standard Peripheral Library.
 * Integrate in the existing action controller with USART1 and state variables in scope.
 * Keep the board's existing initialization and main loop. */
void USART1_IRQHandler(void)
{
    uint8_t cmd, reply;
    if (USART_GetITStatus(USART1, USART_IT_RXNE) != SET) return;
    cmd = (uint8_t)USART_ReceiveData(USART1);
    if (cmd == 0xF0) {
        reply = 0xA5;
    } else {
        switch (cmd) {
        case 0x30: Face_Mode = 1; Action_Mode = 1; break;
        case 0x31: Face_Mode = 5; Action_Mode = 2; break;
        case 0x32: Face_Mode = 1; Action_Mode = 3; break;
        case 0x37: Face_Mode = 4; Action_Mode = 8; break;
        case 0x43: Face_Mode = 6; Action_Mode = 13; break;
        case 0x44: AllLed = 1; break;
        case 0x45: AllLed = 0; break;
        case 0x48: Face_Mode = 6; Action_Mode = 14; break;
        case 0x49: Face_Mode = 6; Action_Mode = 15; break;
        default: return;
        }
        Sustainedmove = 0;
        reply = cmd ^ 0x80;
    }
    if (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == SET)
        USART_SendData(USART1, reply);
}
