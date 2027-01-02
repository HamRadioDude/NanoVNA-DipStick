"""DipStick VNA rev A - single source of truth for parts and connections.
RF/audio core copied from the published NanoVNA-H4 Rev 4.4 schematic (hugen79), which
derives from edy555's NanoVNA. H4 reference designators are kept for copied parts
(R9-R50, C9-C63, U5-U9, L1-L5, Y1) so each one can be traced to the H4 drawing.
New parts use designators from 100 up."""
from collections import defaultdict

PARTS = {}   # ref -> dict(value, fp, lcsc, mpn, pins{pad:net}, note, dnp, side)
def P(ref, value, fp, lcsc, mpn, pins, note='', dnp=False, side='B'):
    assert ref not in PARTS, ref
    PARTS[ref] = dict(value=value, fp=fp, lcsc=lcsc, mpn=mpn, pins={str(k): v for k, v in pins.items()}, note=note, dnp=dnp, side=side)

# ---- generic passives (JLCPCB numbers checked against the catalog on 2026-12-22)
RV = {'0':'C17168','10':'C25077','22':'C25092','27':'C2909343','33':'C25105','49.9':'C25120','56':'C3013179','100':'C25076',
      '200':'C25087','240':'C114755','300':'C25102','390':'C137997','470':'C25117','1k':'C11702','1.2k':'C25862','1.5k':'C25867',
      '2.2k':'C25879','5.1k':'C25905','10k':'C25744','47k':'C25792','100k':'C25741'}
RM = {'0':'0402WGF0000TCE','10':'0402WGF100JTCE','22':'0402WGF220JTCE','27':'FRC0402F27R0TS','33':'0402WGF330JTCE','49.9':'0402WGF499JTCE',
      '56':'FRC0402F56R0TS','100':'0402WGF1000TCE','200':'0402WGF2000TCE','240':'RC0402FR-07240RL','300':'0402WGF3000TCE',
      '390':'RC0402FR-07390RL','470':'0402WGF4700TCE','1k':'0402WGF1001TCE','1.2k':'0402WGF1201TCE','1.5k':'0402WGF1501TCE',
      '2.2k':'0402WGF2201TCE','5.1k':'0402WGF5101TCE','10k':'0402WGF1002TCE','47k':'0402WGF4702TCE','100k':'0402WGF1003TCE'}
def R(ref, v, a, b, note='', dnp=False, side='B'):
    P(ref, v, 'Resistor_SMD:R_0402_1005Metric', RV[v], RM[v], {1: a, 2: b}, note, dnp, side)
CV = {'18p':('C1549','0402CG180J500NT','Capacitor_SMD:C_0402_1005Metric'),
      '2.7n':('C3846860','GRM1555C1H272GE01D','Capacitor_SMD:C_0402_1005Metric'),
      '100n':('C307331','CL05B104KB54PNC','Capacitor_SMD:C_0402_1005Metric'),
      '1u':('C52923','CL05A105KA5NQNC','Capacitor_SMD:C_0402_1005Metric'),
      '10u':('C19702','CL10A106KP8NNNC','Capacitor_SMD:C_0603_1608Metric'),
      '10u25':('C15850','CL21A106KAYNNNE','Capacitor_SMD:C_0805_2012Metric'),
      '22u':('C45783','CL21A226MAQNNNE','Capacitor_SMD:C_0805_2012Metric')}
def C(ref, v, a, b='GND', note='', side='B'):
    l, m, fp = CV[v]
    P(ref, {'10u25':'10u 25V'}.get(v, v), fp, l, m, {1: a, 2: b}, note, side=side)
def FB(ref, a, b, note=''):
    P(ref, '600R bead', 'Inductor_SMD:L_0603_1608Metric', 'C1002', 'GZ1608D601TF', {1: a, 2: b}, note)

# =====================================================================  RF / AUDIO CORE (H4 copy)
P('U5', 'Si5351A-B-GTR', 'Package_SO:MSOP-10_3x3mm_P0.5mm', 'C504891', 'SI5351A-B-GTR',
  {1:'V5351', 2:'TCXO_OUT', 3:'NC_XB', 4:'SCL', 5:'SDA', 6:'CLK2', 7:'V5351', 8:'GND', 9:'CLK1', 10:'CLK0'},
  'DO NOT SUBSTITUTE (no MS5351 / SWC5351). Genuine Skyworks/SiLabs only.')
FB('L2', 'AVDD', 'V5351'); C('C9', '100n', 'V5351'); C('C10', '1u', 'V5351')
P('Y1', '26MHz TCXO 0.5ppm', 'Oscillator:Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm', 'C213404', '1XTW26000MAA',
  {1:'NC_Y1', 2:'GND', 3:'TCXO_OUT', 4:'VTCXO'}, 'H4 Y1. 3225 TCXO, pad 3 = output, pad 4 = supply.')
R('R40', '300', 'AVDD', 'VTCXO'); C('C46', '100n', 'VTCXO')
C('C11', '100n', 'CLK0', 'LO_BUS'); C('C12', '100n', 'CLK1', 'RF_SRC'); R('R49', '0', 'CLK2', 'MCLK')
# mixers: SA612AD/01 footprint also takes the pin-compatible ZeeTK NE602A
MIX_NOTE = 'SOIC-8. First choice NXP SA612AD/01 (H4 Rev<=4.3). Pin-compatible alternative ZeeTK NE602A (H4 Rev 4.4) is UNPROVEN on this board. JLCPCB C2688063 is a pre-order part (zero shelf stock, about 10 days lead).'
for u, lo, vm, ina, inb, oa, ob in [('U6','LO_REF','VMIX_REF','REF_INA','REF_INB','REF_OA','REF_OB'),
                                    ('U7','LO_RFL','VMIX_RFL','RFL_INA','RFL_INB','RFL_OA','RFL_OB'),
                                    ('U8','LO_THR','VMIX_THR','THR_INA','THR_INB','THR_OA','THR_OB')]:
    P(u, 'SA612AD/01', 'Package_SO:SOIC-8_3.9x4.9mm_P1.27mm', 'C2688063', 'SA612AD/01,118',
      {1:ina, 2:inb, 3:'GND', 4:oa, 5:ob, 6:lo, 7:'NC_'+u+'_7', 8:vm}, MIX_NOTE)
for r, c, fb, cb, c10, rb, lo, vm, src in [('R26','C19','L3','C39','C43','R46','LO_REF','VMIX_REF','LOS_REF'),
                                            ('R27','C20','L4','C41','C44','R44','LO_RFL','VMIX_RFL','LOS_RFL'),
                                            ('R28','C21','L5','C42','C48','R43','LO_THR','VMIX_THR','LOS_THR')]:
    R(r, '300', 'LO_BUS', src); C(c, '100n', src, lo); FB(fb, '+5V', vm); C(cb, '1u', vm); C(c10, '10u', '+5V'); R(rb, '2.2k', lo, vm)
# reference channel
R('R16', '470', 'RF_SRC', 'REF_TAP'); R('R17', '27', 'REF_TAP', 'GND'); C('C13', '100n', 'REF_TAP', 'REF_INA'); C('C14', '100n', 'GND', 'REF_INB')
# bridge, port 1
R('R14', '56', 'RF_SRC', 'GND'); R('R10', '49.9', 'RF_SRC', 'BR_A'); R('R11', '49.9', 'RF_SRC', 'BR_B'); R('R12', '49.9', 'BR_B', 'GND'); R('R9', '200', 'BR_A', 'BR_B')
C('C55', '10u25', 'PORT1', 'BR_A', 'DC block. H4 uses 10u; here 25 V rated 0805.')
R('R18', '390', 'BR_B', 'RFL_TA'); R('R21', '49.9', 'RFL_TA', 'GND'); C('C15', '100n', 'RFL_TA', 'RFL_INA')
R('R19', '390', 'BR_A', 'RFL_TB'); R('R20', '49.9', 'RFL_TB', 'GND'); C('C16', '100n', 'RFL_TB', 'RFL_INB')
# port 2
C('C56', '10u25', 'PORT2', 'THR_IN', 'DC block, 25 V rated 0805.')
R('R24', '56', 'THR_IN', 'GND'); R('R22', '240', 'THR_IN', 'THR_TA'); R('R23', '240', 'GND', 'THR_TB'); R('R25', '49.9', 'THR_TA', 'THR_TB')
C('C17', '100n', 'THR_TA', 'THR_INA'); C('C18', '100n', 'THR_TB', 'THR_INB')
# IF filters into the codec
for (r, cf, cc, src, mid, dst) in [('R32','C28','C22','REF_OA','REF_FA','IN2_R'), ('R33','C29','C23','REF_OB','REF_FB','IN2_L'),
                                   ('R34','C30','C24','RFL_OA','RFL_FA','IN3_R'), ('R35','C31','C25','RFL_OB','RFL_FB','IN3_L'),
                                   ('R36','C32','C26','THR_OA','THR_FA','IN1_R'), ('R37','C33','C27','THR_OB','THR_FB','IN1_L')]:
    R(r, '5.1k', src, mid); C(cf, '2.7n', mid); C(cc, '100n', mid, dst)
P('U9', 'TLV320AIC3204IRHBR', 'Package_DFN_QFN:Texas_RHB0032E_VQFN-32-1EP_5x5mm_P0.5mm_EP3.45x3.45mm_ThermalVias', 'C24109', 'TLV320AIC3204IRHBR',
  {1:'MCLK', 2:'I2S_BCLK', 3:'I2S_WCLK', 4:'NC_DIN', 5:'I2S_DOUT', 6:'VCODEC', 7:'GND', 8:'NC_SCLK', 9:'SCL', 10:'SDA', 11:'NC_MISO', 12:'GND',
   13:'IN1_L', 14:'IN1_R', 15:'IN2_L', 16:'IN2_R', 17:'GND', 18:'CODEC_REF', 19:'NC_MICBIAS', 20:'IN3_L', 21:'IN3_R', 22:'NC_LOL', 23:'NC_LOR',
   24:'CODEC_AVDD', 25:'NC_HPL', 26:'VCODEC', 27:'NC_HPR', 28:'GND', 29:'CODEC_DVDD', 30:'VCODEC', 31:'CODEC_RST', 32:'NC_GPIO', 33:'GND'})
FB('L1', 'AVDD', 'VCODEC'); C('C34', '1u', 'VCODEC'); C('C35', '1u', 'CODEC_DVDD'); C('C36', '1u', 'CODEC_AVDD'); C('C37', '1u', 'CODEC_REF')
R('R38', '10k', 'VCODEC', 'CODEC_RST'); C('C38', '100n', 'CODEC_RST'); R('R4', '0', 'CODEC_RST', 'PB14', 'Not fitted, as on the H4.', dnp=True)

# =====================================================================  PORTS (new)
NCON = 'Edge-launch for a 4-hole flange jack (25.4 mm flange, 18.3 mm hole square): N female first choice; an SO-239 with the same flange also fits. Flange bolts to the case, pin solders to the pad. Hand-fit.'
P('J1', 'N jack PORT 1', 'dipstick:N_FLANGE_EDGE', '', 'N-KFD type (LCSC C20415800) or Amphenol 172117 class', {1:'PORT1', 2:'GND'}, NCON, dnp=True)
P('J2', 'N jack PORT 2', 'dipstick:N_FLANGE_EDGE', '', 'N-KFD type (LCSC C20415800) or Amphenol 172117 class', {1:'PORT2', 2:'GND'}, NCON, dnp=True)
ESD = 'New. 0.25 pF bidirectional ESD diode on the instrument side of the DC block.'
P('D101', 'ESD 0.25pF', 'Diode_SMD:D_SOD-882', 'C3029033', 'RCLAMP0521P.TCT', {1:'BR_A', 2:'GND'}, ESD)
P('D102', 'ESD 0.25pF', 'Diode_SMD:D_SOD-882', 'C3029033', 'RCLAMP0521P.TCT', {1:'THR_IN', 2:'GND'}, ESD)

# =====================================================================  PROCESSOR
MCU = {1:'V_RTC', 2:'LED', 3:'OSC32_IN', 4:'OSC32_OUT', 5:'OSC_IN', 6:'OSC_OUT', 7:'NRST', 8:'CC1_SENSE', 9:'CC2_SENSE', 10:'HW_REV', 11:'CHG_FAST',
       12:'GND', 13:'VDDA', 14:'VBAT_SENSE', 15:'KEY_LEFT', 16:'KEY_PUSH', 17:'KEY_RIGHT', 18:'GND', 19:'VDD', 20:'CHG_PGOOD', 21:'BL_CTRL',
       22:'TOUCH_XP', 23:'TOUCH_YP', 24:'KEY_MENU', 25:'ESP_EN', 26:'TOUCH_XN', 27:'TOUCH_YN', 28:'VBAT_SENSE_EN', 29:'PB10', 30:'SD_CS',
       31:'GND', 32:'VDD', 33:'I2S_WCLK', 34:'I2S_BCLK', 35:'PB14', 36:'I2S_DOUT', 37:'ENC_A', 38:'ENC_B', 39:'CHG_STAT', 40:'KEY_BACK',
       41:'MCO', 42:'UART_TX', 43:'UART_RX', 44:'USB_DM', 45:'USB_DP', 46:'SWDIO', 47:'GND', 48:'VDD', 49:'SWCLK', 50:'LCD_RESET',
       51:'FL_SCK', 52:'FL_MISO', 53:'FL_MOSI', 54:'FL_CS', 55:'SPI_SCLK', 56:'SPI_MISO', 57:'SPI_MOSI', 58:'LCD_CS', 59:'LCD_CD', 60:'BOOT0',
       61:'PB8', 62:'PB9', 63:'GND', 64:'VDD'}
P('U4', 'STM32F303RET6', 'Package_QFP:LQFP-64_10x10mm_P0.5mm', 'C183214', 'STM32F303RET6', MCU, '512 KB flash, 80 KB RAM (H4: STM32F303CCT6, 256 KB / 48 KB).')
for i, r in enumerate(['C101', 'C102', 'C103', 'C104']): C(r, '100n', 'VDD')
C('C105', '10u', 'VDD'); FB('L101', 'VDD', 'VDDA'); C('C106', '1u', 'VDDA'); C('C107', '100n', 'VDDA')
P('X1', '8MHz 12pF', 'Crystal:Crystal_SMD_3225-4Pin_3.2x2.5mm', 'C2682775', 'X32258MOB4SI', {1:'OSC_IN', 2:'GND', 3:'OSC_OUT', 4:'GND'})
C('C78', '18p', 'OSC_IN'); C('C79', '18p', 'OSC_OUT')
P('X2', '32.768kHz', 'Crystal:Crystal_SMD_3215-2Pin_3.2x1.5mm', 'C32346', 'Q13FC13500004', {1:'OSC32_IN', 2:'OSC32_OUT'})
C('C57', '18p', 'OSC32_IN'); C('C60', '18p', 'OSC32_OUT')
C('C108', '100n', 'NRST'); R('R6', '10k', 'BOOT0', 'GND')
TACT = ('dipstick:SW_TS-1187A', 'C318884', 'TS-1187A-B-A-B')
def KEY(ref, a, b, note, side='F'):
    P(ref, 'key', TACT[0], TACT[1], TACT[2], {1: a, 2: 'NC_%s_2' % ref, 3: 'NC_%s_3' % ref, 4: b}, note, side=side)
KEY('SW101', 'NRST', 'GND', 'RESET (recessed, back side)', side='B'); KEY('SW102', 'BOOT0', 'VDD', 'BOOT/DFU: hold while switching on (back side)', side='B')
R('R101', '33', 'PB8', 'SCL', 'New: I2C series resistor'); R('R102', '33', 'PB9', 'SDA', 'New: I2C series resistor')
R('R7', '2.2k', 'VDD', 'SCL'); R('R8', '2.2k', 'VDD', 'SDA')
R('R47', '1.5k', 'VDD', 'USB_DP', 'USB pull-up as on the H4')
R('R3', '2.2k', 'LED', 'LED_A'); P('LED2', 'white', 'LED_SMD:LED_0603_1608Metric', 'C2290', 'KT-0603W', {1:'GND', 2:'LED_A'}, 'status LED on PC13', side='F')
R('R103', '10k', 'VDD', 'HW_REV', 'Board revision strap: R103/R104 = 10k/10k means rev A (ADC reads half scale)'); R('R104', '10k', 'HW_REV', 'GND')
P('J101', 'SWD 1x5', 'Connector_PinHeader_2.54mm:PinHeader_1x05_P2.54mm_Vertical', '', '', {1:'VDD', 2:'SWCLK', 3:'GND', 4:'SWDIO', 5:'NRST'}, 'SWD header, same order as the H4 P2 (VDD, SWCLK, GND, SWDIO, NRST)', dnp=True)

# =====================================================================  CONTROLS (front side)
R('R5', '1.5k', 'VDD', 'KEY_COM', 'as H4 R5')
KEY('SW1', 'KEY_COM', 'KEY_LEFT', 'LEFT  (H4 lever left, PA1)'); KEY('SW2', 'KEY_COM', 'KEY_PUSH', 'OK (H4 lever push, PA2)'); KEY('SW3', 'KEY_COM', 'KEY_RIGHT', 'RIGHT (H4 lever right, PA3)')
KEY('SW4', 'KEY_COM', 'KEY_MENU', 'MENU (new, PC4)'); KEY('SW5', 'KEY_COM', 'KEY_BACK', 'BACK (new, PC9)')
R('R105', '100k', 'KEY_MENU', 'GND'); R('R106', '100k', 'KEY_BACK', 'GND')
P('ENC1', 'EC11 encoder + push', 'Rotary_Encoder:RotaryEncoder_Alps_EC11E-Switch_Vertical_H20mm', 'C470754', 'EC11E15244B2',
  {'A':'ENC_A', 'B':'ENC_B', 'C':'GND', 'S1':'KEY_COM', 'S2':'KEY_PUSH', 'MP':'GND'}, 'Through-hole, hand-fit. A/B on PC6/PC7 = TIM8 CH1/CH2 (hardware quadrature; TIM3 is taken by the firmware tick). Push is in parallel with OK.', dnp=True, side='F')
R('R107', '10k', 'VDD', 'ENC_A'); R('R108', '10k', 'VDD', 'ENC_B'); C('C109', '100n', 'ENC_A'); C('C110', '100n', 'ENC_B')

# =====================================================================  DISPLAY (H4 P4 pin-out, 40-pin 0.5 mm)
LCD = {1:'TOUCH_XP', 2:'TOUCH_YP', 3:'TOUCH_XN', 4:'TOUCH_YN', 5:'GND', 6:'VDD', 7:'VDD', 8:'NC_FMARK', 9:'LCD_CS', 10:'LCD_CD', 11:'SPI_SCLK', 12:'VDD',
       13:'SPI_MOSI', 14:'SPI_MISO', 15:'LCD_RESET', 16:'GND', 33:'VCC', 34:'BL_K', 35:'BL_K', 36:'BL_K', 37:'GND', 38:'VDD', 39:'VDD', 40:'VDD', 'MP':'GND'}
LCD.update({i: 'GND' for i in range(17, 33)})
P('J102', 'FPC 40P 0.5mm', 'Connector_FFC-FPC:Hirose_FH12-40S-0.5SH_1x40-1MP_P0.50mm_Horizontal', 'C202114', 'FH12-40S-0.5SH(55)', LCD,
  'Same pin-out as H4 P4 (ST7796S panel, 4-wire SPI, IM0-2 high, 4-wire resistive touch). Bottom-contact. PIN-1 SIDE MUST BE CHECKED AGAINST THE CHOSEN PANEL DRAWING.')
R('R13', '10k', 'BL_CTRL', 'BL_REF'); R('R30', '2.2k', 'BL_REF', 'GND'); C('C111', '1u', 'BL_REF', 'GND', 'New: lets PA5 run as PWM (TIM2_CH1) or DAC')
P('U15', 'LMV321', 'Package_TO_SOT_SMD:SOT-23-5', 'C7972', 'LMV321IDBVR', {1:'BL_REF', 2:'GND', 3:'BL_FB', 4:'BL_DRV', 5:'VCC'}); C('C54', '100n', 'VCC')
R('R39', '1.5k', 'BL_DRV', 'BL_B'); P('Q1', 'SS8050', 'Package_TO_SOT_SMD:SOT-23', 'C7420370', 'SS8050', {1:'BL_B', 2:'BL_SNS', 3:'BL_K'})
P('R45', '3.9R 0603', 'Resistor_SMD:R_0603_1608Metric', 'C2933216', 'FRC0603F3R90TS', {'1':'BL_SNS', '2':'GND'}, 'sets full backlight current (about 150 mA)')
R('R31', '5.1k', 'BL_SNS', 'BL_FB')

# =====================================================================  STORAGE
P('J103', 'microSD', 'Connector_Card:microSD_HC_Hirose_DM3AT-SF-PEJM5', 'C114218', 'DM3AT-SF-PEJM5',
  {1:'NC_SD_D2', 2:'SD_CS', 3:'SPI_MOSI', 4:'VSD', 5:'SPI_SCLK', 6:'GND', 7:'SD_DO', 8:'NC_SD_D1', 9:'SD_DET', 10:'GND', 11:'GND'})
FB('L6', 'VDD', 'VSD'); C('C52', '1u', 'VSD'); C('C112', '10u', 'VSD'); R('R109', '47k', 'VDD', 'SD_CS'); R('R110', '10k', 'SD_DET', 'PB10', 'series: stock firmware drives PB10 as an output')
P('U101', '74LVC1G125', 'Package_TO_SOT_SMD:SOT-23-5', 'C23654', 'SN74LVC1G125DBVR', {1:'SD_CS', 2:'SD_DO', 3:'GND', 4:'SPI_MISO', 5:'VDD'},
  'New: card data-out reaches the shared SPI line only while SD_CS is low, so a card cannot hold the bus.'); C('C113', '100n', 'VDD'); R('R111', '47k', 'VDD', 'SD_DO')
P('U102', 'W25Q128JVSIQ', 'Package_SO:SOIC-8_5.23x5.23mm_P1.27mm', 'C97521', 'W25Q128JVSIQ',
  {1:'FL_CS', 2:'FL_MISO', 3:'VDD', 4:'GND', 5:'FL_MOSI', 6:'FL_SCK', 7:'VDD', 8:'VDD'}, 'New: 16 MB flash on its own bus (SPI3, PC10-12, CS PD2)')
C('C114', '100n', 'VDD'); R('R112', '10k', 'VDD', 'FL_CS')

# =====================================================================  USB, CHARGER, POWER
P('J104', 'USB-C', 'Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12', 'C165948', 'TYPE-C-31-M-12',
  {'A1':'GND', 'A4':'VBUS', 'A5':'CC1', 'A6':'USB_DP', 'A7':'USB_DM', 'A8':'NC_SBU1', 'A9':'VBUS', 'A12':'GND',
   'B1':'GND', 'B4':'VBUS', 'B5':'CC2', 'B6':'USB_DP', 'B7':'USB_DM', 'B8':'NC_SBU2', 'B9':'VBUS', 'B12':'GND', 'S1':'GND'})
P('R41', '5.1k', 'Resistor_SMD:R_0402_1005Metric', 'C25905', '0402WGF5101TCE', {'1':'CC1', '2':'GND'}); P('R42', '5.1k', 'Resistor_SMD:R_0402_1005Metric', 'C25905', '0402WGF5101TCE', {'1':'CC2', '2':'GND'})
R('R113', '10k', 'CC1', 'CC1_SENSE', 'New: lets the firmware read the source current advertisement (0.4 V default, 0.9 V 1.5 A, 1.7 V 3 A)'); R('R114', '10k', 'CC2', 'CC2_SENSE'); C('C115', '100n', 'CC1_SENSE'); C('C116', '100n', 'CC2_SENSE')
P('D1', 'USBLC6-2SC6', 'Package_TO_SOT_SMD:SOT-23-6', 'C2827654', 'USBLC6-2SC6', {1:'USB_DM', 2:'GND', 3:'USB_DP', 4:'USB_DP', 5:'VBUS', 6:'USB_DM'}, 'replaces H4 SR05')
P('U103', 'BQ24073RGTR', 'Package_DFN_QFN:VQFN-16-1EP_3x3mm_P0.5mm_EP1.68x1.68mm_ThermalVias', 'C15220', 'BQ24073RGTR',
  {1:'CHG_TS', 2:'VBAT', 3:'VBAT', 4:'GND', 5:'CHG_EN2', 6:'CHG_EN1', 7:'CHG_PGOOD', 8:'GND', 9:'CHG_STAT', 10:'VSYS', 11:'VSYS', 12:'CHG_ILIM',
   13:'VBUS', 14:'NC_TMR', 15:'GND', 16:'CHG_ISET', 17:'GND'},
  'New: power-path charger. Input limit 500 mA by default; firmware raises it to about 1 A (R116) by driving CHG_FAST high. SYS is 4.4 V on USB.')
C('C117', '10u25', 'VBUS'); C('C118', '10u', 'VSYS'); C('C119', '10u', 'VSYS'); C('C120', '10u', 'VBAT')
R('R115', '10k', 'CHG_TS', 'GND', 'fixed 10k = temperature sensing off'); R('R116', '1.5k', 'CHG_ILIM', 'GND', 'fast input limit about 1.07 A'); R('R117', '1.2k', 'CHG_ISET', 'GND', 'charge current about 0.74 A')
R('R118', '100k', 'CHG_EN2', 'GND'); R('R119', '0', 'CHG_FAST', 'CHG_EN2'); R('R120', '100k', 'VSYS', 'CHG_EN1')
P('Q101', '2N7002', 'Package_TO_SOT_SMD:SOT-23', 'C8545', '2N7002', {1:'CHG_FAST', 2:'GND', 3:'CHG_EN1'}, 'inverts CHG_FAST for EN1')
R('R121', '2.2k', 'VSYS', 'CHG_LED_A'); P('LED1', 'red', 'LED_SMD:LED_0603_1608Metric', 'C2286', 'KT-0603R', {1:'CHG_STAT', 2:'CHG_LED_A'}, 'charging', side='F')
R('R122', '100k', 'VDD', 'CHG_PGOOD')
P('J105', 'JST-PH 2P battery', 'Connector_JST:JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal', 'C3029440', 'WAFER-PH2.0-2PWB', {1:'BATT_RAW', 2:'GND', 'MP':'GND'},
  'Single Li-ion/LiPo cell WITH its own protection circuit. Pin 1 = +. Check the pack polarity before plugging in.')
# on/off: slide switch only steers a FET gate, so it carries no load current
P('SW6', 'slide switch', 'Button_Switch_SMD:SW_SPDT_PCM12', 'C431540', 'MSK12C02', {1:'GND', 2:'PWR_G', 3:'NC_SW6', '':'GND'}, 'power on/off')
R('R123', '100k', 'VSYS', 'PWR_G'); P('Q2', 'AO3401A', 'Package_TO_SOT_SMD:SOT-23', 'C15127', 'AO3401A', {1:'PWR_G', 2:'VSYS', 3:'VCC'}, 'main power switch')
C('C2', '10u', 'VCC')
LDO = ('Package_TO_SOT_SMD:SOT-23-5', 'C82942', 'ME6211C33M5G-N')
P('U11', 'ME6211 3.3V', *LDO, {1:'VCC', 2:'GND', 3:'VCC', 4:'NC_U11', 5:'VDD'}, 'digital 3.3 V (H4: XC6204)'); C('C53', '10u', 'VDD')
P('U3', 'ME2135A50M6G', 'Package_TO_SOT_SMD:SOT-23-6', 'C610263', 'ME2135A50M6G', {1:'+5V', 2:'GND', 3:'VCC', 4:'CP_N', 5:'VCC', 6:'CP_P'}, '5 V charge pump for the mixers, as H4')
C('C63', '10u', 'CP_P', 'CP_N'); C('C61', '10u', 'VCC'); C('C62', '10u', '+5V')
P('U10', 'ME6211 3.3V', *LDO, {1:'+5V', 2:'GND', 3:'+5V', 4:'NC_U10', 5:'AVDD'}, 'analog 3.3 V from the 5 V rail, as H4'); C('C3', '1u', '+5V'); C('C40', '10u', 'AVDD'); C('C4', '1u', 'AVDD')
P('U104', 'XC6206P332MR', 'Package_TO_SOT_SMD:SOT-23', 'C5446', 'XC6206P332MR-G', {1:'GND', 2:'V_RTC', 3:'VBAT'}, 'New: keeps the clock running from the cell (1 uA). Replaces the H4 diode into the VBAT pin, which exceeded the pin rating on a full cell.')
C('C121', '1u', 'VBAT'); C('C122', '1u', 'V_RTC')
# battery gauge: switched divider straight on the cell
P('Q102', 'AO3401A', 'Package_TO_SOT_SMD:SOT-23', 'C15127', 'AO3401A', {1:'VS_G', 2:'VBAT', 3:'VS_TOP'}); R('R124', '100k', 'VBAT', 'VS_G')
P('Q104', 'AO3401A', 'Package_TO_SOT_SMD:SOT-23', 'C15127', 'AO3401A', {1:'GND', 2:'VBAT', 3:'BATT_RAW'}, 'New: reverse-battery protection. Drain to the connector, source to VBAT, gate to GND. A reversed cell holds the FET off.')
P('Q103', '2N7002', 'Package_TO_SOT_SMD:SOT-23', 'C8545', '2N7002', {1:'VBAT_SENSE_EN', 2:'GND', 3:'VS_G'}); R('R125', '100k', 'VBAT_SENSE_EN', 'GND')
R('R126', '100k', 'VS_TOP', 'VBAT_SENSE'); R('R127', '100k', 'VBAT_SENSE', 'GND'); C('C123', '100n', 'VBAT_SENSE')

# =====================================================================  WIRELESS (hard power-off)
P('U105', 'ME6211 3.3V', *LDO, {1:'VCC', 2:'GND', 3:'ESP_EN', 4:'NC_U105', 5:'ESP_3V3'}, 'ESP32 supply. Off unless the firmware drives ESP_EN high.')
R('R128', '100k', 'ESP_EN', 'GND'); C('C124', '10u', 'VCC'); C('C125', '22u', 'ESP_3V3'); C('C126', '100n', 'ESP_3V3')
P('U106', 'ESP32-C3-WROOM-02-N4', 'RF_Module:ESP32-C3-WROOM-02', 'C2934560', 'ESP32-C3-WROOM-02-N4',
  {1:'ESP_3V3', 2:'ESP_CHIP_EN', 3:'NC_E4', 4:'NC_E5', 5:'NC_E6', 6:'NC_E7', 7:'ESP_IO8', 8:'ESP_IO9', 9:'GND', 10:'NC_E10', 11:'ESP_RXD', 12:'ESP_TXD',
   13:'NC_E18', 14:'NC_E19', 15:'NC_E3', 16:'ESP_IO2', 17:'NC_E1', 18:'NC_E0', 19:'GND'}, 'Bluetooth LE + Wi-Fi. Needs its own firmware (UART bridge) loaded through J106.')
R('R129', '10k', 'ESP_3V3', 'ESP_CHIP_EN'); C('C127', '1u', 'ESP_CHIP_EN'); R('R130', '10k', 'ESP_3V3', 'ESP_IO8'); R('R131', '10k', 'ESP_3V3', 'ESP_IO9'); R('R132', '10k', 'ESP_3V3', 'ESP_IO2')
R('R133', '1k', 'UART_TX', 'ESP_RXD', 'series resistors stop the unpowered module being fed through its pins'); R('R134', '1k', 'ESP_TXD', 'UART_RX')
P('J106', 'ESP prog 1x6', 'Connector_PinHeader_2.54mm:PinHeader_1x06_P2.54mm_Vertical', '', '', {1:'ESP_3V3', 2:'GND', 3:'ESP_TXD', 4:'ESP_RXD', 5:'ESP_IO9', 6:'ESP_CHIP_EN'}, 'ESP32 programming pads', dnp=True)

# =====================================================================  TEST POINTS (labelled on the silkscreen)
for i, n in enumerate(['VBUS', 'VSYS', 'VBAT', 'VCC', 'VDD', '+5V', 'AVDD', 'GND', 'GND', 'MCLK', 'SCL', 'SDA', 'UART_TX', 'UART_RX', 'MCO', 'PB14']):
    P('TP%d' % (i + 1), 'TP ' + n, 'TestPoint:TestPoint_Pad_D1.5mm', '', '', {1: n}, dnp=True)

def nets():
    n = defaultdict(list)
    for ref, p in PARTS.items():
        for pad, net in p['pins'].items(): n[net].append((ref, pad))
    return n
