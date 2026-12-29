/*
 * f105_support.c
 *
 * STM32F105 register blocks and GPIO configuration shared by firmware
 * components built for that MCU, including builds whose main MCU differs.
 */

struct flash emu_flash;
struct pwr emu_pwr;
struct rcc emu_rcc;
struct gpio emu_gpio[7];
struct afio emu_afio;
struct i2c emu_i2c[2];

void gpio_configure_pin(GPIO gpio, unsigned int pin, unsigned int mode)
{
    gpio_write_pin(gpio, pin, mode >> 4);
    mode &= 0xfu;
    if (pin >= 8) {
        pin -= 8;
        gpio->crh = (gpio->crh & ~(0xfu << (pin << 2))) | (mode << (pin << 2));
    } else {
        gpio->crl = (gpio->crl & ~(0xfu << (pin << 2))) | (mode << (pin << 2));
    }
}
