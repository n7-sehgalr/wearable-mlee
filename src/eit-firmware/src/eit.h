
void adc_collect_samples(uint32_t * sample_array, uint16_t samples);
void adc_start_samples(volatile uint32_t * sample_array, uint16_t samples);


// ======================================================================
// Fast serial formatting helpers (avoids printf_float under nano.specs
// and sends an entire CSV line in a single usb_serial_write call)
// ======================================================================
static void appendUint32(char*& p, uint32_t v)
{
    char tmp[10];
    int n = 0;
    do {
        tmp[n++] = (char)('0' + (v % 10U));
        v /= 10U;
    } while (v > 0U);
    while (n > 0) {
        *p++ = tmp[--n];
    }
}

static void appendFixed4(char*& p, float val)
{
    if (!isfinite(val)) {
        *p++ = '0'; *p++ = '.'; *p++ = '0'; *p++ = '0'; *p++ = '0'; *p++ = '0';
        return;
    }
    bool neg = (val < 0.0f);
    if (neg) {
        val = -val;
    }
    if (val > 200000.0f) {
        val = 200000.0f;
    }
    uint32_t scaled = (uint32_t)(val * 10000.0f + 0.5f);
    if (neg && scaled > 0U) {
        *p++ = '-';
    }
    uint32_t whole = scaled / 10000U;
    uint32_t frac  = scaled % 10000U;
    appendUint32(p, whole);
    *p++ = '.';
    *p++ = (char)('0' + ((frac / 1000U) % 10U));
    *p++ = (char)('0' + ((frac / 100U) % 10U));
    *p++ = (char)('0' + ((frac / 10U) % 10U));
    *p++ = (char)('0' + (frac % 10U));
}

static inline void send_eit_packet(unsigned long timestamp,
                                   float mag1, float mag2,
                                   float phase1, float phase2)
{
    char buf[96];
    char* p = buf;
    appendUint32(p, (uint32_t)timestamp); *p++ = ',';
    appendFixed4(p, mag1);   *p++ = ',';
    appendFixed4(p, mag2);   *p++ = ',';
    appendFixed4(p, phase1); *p++ = ',';
    appendFixed4(p, phase2);
    *p++ = '\r';
    *p++ = '\n';
    Serial.write((const uint8_t*)buf, (size_t)(p - buf));
}


// ======================================================================
// Non-blocking I2C2 burst reader for BNO055 (34 bytes: 0x14 .. 0x35)
// ======================================================================
// Reads Gyro(6) + Euler(6) + Quat(8) + LinearAccel(6) + Gravity(6) +
// Temp(1) + CalibStat(1) in a single non-blocking I2C transaction so
// EIT acquisition is never stalled by I2C bus waits or clock stretching.
// ======================================================================
enum class ImuI2cState : uint8_t {
    IDLE = 0,
    WAIT_IDLE,
    WAIT_START,
    WAIT_ADDR_W,
    WAIT_REG,
    WAIT_RSTART,
    WAIT_ADDR_R,
    WAIT_RX_BYTES,
};

static ImuI2cState g_eImuI2cState = ImuI2cState::IDLE;
static uint32_t g_iImuI2cStepUs = 0;
static uint32_t g_iImuPrevTimerUs = 0;
static uint32_t g_iImuSampleTimestampUs = 0;
static uint8_t g_auImuRxBuf[34];
static uint8_t g_uImuRxCount = 0;
static bool g_bImuPacketReady = false;

static const uint32_t IMU_PACKET_INTERVAL_US = 10000U; // 100 Hz
static const uint32_t IMU_I2C_TIMEOUT_US     = 2500U;  // non-blocking per-step limit
static const uint8_t  IMU_BNO055_ADDR        = BNO055_ADDRESS_A;
static const uint8_t  IMU_BURST_START_REG    = Adafruit_BNO055::BNO055_GYRO_DATA_X_LSB_ADDR; // 0x14
static const uint8_t  IMU_BURST_LEN          = 34U; // 0x14..0x35 inclusive

static inline void imu_i2c_abort()
{
    I2C2_C1 = 0;
    I2C2_C1 = I2C_C1_IICEN;
    I2C2_S = I2C_S_IICIF | I2C_S_ARBL;
    g_eImuI2cState = ImuI2cState::IDLE;
}

inline void imu_abort_if_busy()
{
    if (g_eImuI2cState != ImuI2cState::IDLE) {
        imu_i2c_abort();
    }
    g_bImuPacketReady = false;
}

inline void imu_reset_schedule()
{
    g_iImuPrevTimerUs = micros();
    imu_abort_if_busy();
}

void imu_poll_step()
{
    if (!g_bImuConnected) {
        return;
    }

    switch (g_eImuI2cState) {
        case ImuI2cState::IDLE: {
            if (g_bImuPacketReady) {
                return;
            }
            uint32_t now = micros();
            if ((int32_t)(now - (g_iImuPrevTimerUs + IMU_PACKET_INTERVAL_US)) >= 0) {
                g_iImuPrevTimerUs += IMU_PACKET_INTERVAL_US;
                if ((int32_t)(now - (g_iImuPrevTimerUs + IMU_PACKET_INTERVAL_US)) >= 0) {
                    g_iImuPrevTimerUs = now;
                }
                g_iImuSampleTimestampUs = now;
                I2C2_S = I2C_S_IICIF | I2C_S_ARBL;
                if (I2C2_C1 & I2C_C1_MST) {
                    I2C2_C1 = I2C_C1_IICEN;
                }
                g_iImuI2cStepUs = now;
                g_eImuI2cState = ImuI2cState::WAIT_IDLE;
            }
            return;
        }

        case ImuI2cState::WAIT_IDLE: {
            if (I2C2_S & I2C_S_BUSY) {
                if ((uint32_t)(micros() - g_iImuI2cStepUs) > IMU_I2C_TIMEOUT_US) {
                    imu_i2c_abort();
                }
                return;
            }
            I2C2_C1 = I2C_C1_IICEN | I2C_C1_MST | I2C_C1_TX;
            g_iImuI2cStepUs = micros();
            g_eImuI2cState = ImuI2cState::WAIT_START;
            return;
        }

        case ImuI2cState::WAIT_START: {
            if (!(I2C2_S & I2C_S_BUSY)) {
                if ((uint32_t)(micros() - g_iImuI2cStepUs) > 500U) {
                    imu_i2c_abort();
                }
                return;
            }
            I2C2_D = (uint8_t)(IMU_BNO055_ADDR << 1);
            g_iImuI2cStepUs = micros();
            g_eImuI2cState = ImuI2cState::WAIT_ADDR_W;
            return;
        }

        case ImuI2cState::WAIT_ADDR_W: {
            uint8_t status = I2C2_S;
            if (!(status & I2C_S_IICIF)) {
                if (!(status & I2C_S_BUSY) || (uint32_t)(micros() - g_iImuI2cStepUs) > IMU_I2C_TIMEOUT_US) {
                    imu_i2c_abort();
                }
                return;
            }
            I2C2_S = I2C_S_IICIF;
            status = I2C2_S;
            if ((status & (I2C_S_ARBL | I2C_S_RXAK)) || !(status & I2C_S_BUSY)) {
                I2C2_C1 = I2C_C1_IICEN;
                g_eImuI2cState = ImuI2cState::IDLE;
                return;
            }
            I2C2_D = IMU_BURST_START_REG;
            g_iImuI2cStepUs = micros();
            g_eImuI2cState = ImuI2cState::WAIT_REG;
            return;
        }

        case ImuI2cState::WAIT_REG: {
            uint8_t status = I2C2_S;
            if (!(status & I2C_S_IICIF)) {
                if (!(status & I2C_S_BUSY) || (uint32_t)(micros() - g_iImuI2cStepUs) > IMU_I2C_TIMEOUT_US) {
                    imu_i2c_abort();
                }
                return;
            }
            I2C2_S = I2C_S_IICIF;
            status = I2C2_S;
            if ((status & (I2C_S_ARBL | I2C_S_RXAK)) || !(status & I2C_S_BUSY)) {
                I2C2_C1 = I2C_C1_IICEN;
                g_eImuI2cState = ImuI2cState::IDLE;
                return;
            }
            I2C2_C1 = I2C_C1_IICEN | I2C_C1_MST | I2C_C1_RSTA | I2C_C1_TX;
            g_iImuI2cStepUs = micros();
            g_eImuI2cState = ImuI2cState::WAIT_RSTART;
            return;
        }

        case ImuI2cState::WAIT_RSTART: {
            if (!(I2C2_S & I2C_S_BUSY)) {
                if ((uint32_t)(micros() - g_iImuI2cStepUs) > 500U) {
                    imu_i2c_abort();
                }
                return;
            }
            I2C2_D = (uint8_t)((IMU_BNO055_ADDR << 1) | 1U);
            g_iImuI2cStepUs = micros();
            g_eImuI2cState = ImuI2cState::WAIT_ADDR_R;
            return;
        }

        case ImuI2cState::WAIT_ADDR_R: {
            uint8_t status = I2C2_S;
            if (!(status & I2C_S_IICIF)) {
                if (!(status & I2C_S_BUSY) || (uint32_t)(micros() - g_iImuI2cStepUs) > IMU_I2C_TIMEOUT_US) {
                    imu_i2c_abort();
                }
                return;
            }
            I2C2_S = I2C_S_IICIF;
            status = I2C2_S;
            if ((status & (I2C_S_RXAK | I2C_S_ARBL)) || !(status & I2C_S_BUSY)) {
                I2C2_C1 = I2C_C1_IICEN;
                g_eImuI2cState = ImuI2cState::IDLE;
                return;
            }
            I2C2_C1 = I2C_C1_IICEN | I2C_C1_MST;
            volatile uint8_t dummy = I2C2_D;
            (void)dummy;
            g_uImuRxCount = 0;
            g_iImuI2cStepUs = micros();
            g_eImuI2cState = ImuI2cState::WAIT_RX_BYTES;
            return;
        }

        case ImuI2cState::WAIT_RX_BYTES: {
            uint8_t status = I2C2_S;
            if (!(status & I2C_S_IICIF)) {
                if ((uint32_t)(micros() - g_iImuI2cStepUs) > IMU_I2C_TIMEOUT_US) {
                    imu_i2c_abort();
                }
                return;
            }
            I2C2_S = I2C_S_IICIF;
            status = I2C2_S;
            if ((status & I2C_S_ARBL) || !(status & I2C_S_BUSY)) {
                imu_i2c_abort();
                return;
            }
            uint8_t remaining = (uint8_t)(IMU_BURST_LEN - g_uImuRxCount);
            if (remaining > 1U) {
                if (remaining == 2U) {
                    I2C2_C1 = I2C_C1_IICEN | I2C_C1_MST | I2C_C1_TXAK;
                }
                g_auImuRxBuf[g_uImuRxCount++] = I2C2_D;
                g_iImuI2cStepUs = micros();
            } else {
                I2C2_C1 = I2C_C1_IICEN | I2C_C1_MST | I2C_C1_TX;
                g_auImuRxBuf[g_uImuRxCount++] = I2C2_D;
                __asm__("nop");
                __asm__("nop");
                __asm__("nop");
                I2C2_C1 = I2C_C1_IICEN;
                g_bImuPacketReady = true;
                g_eImuI2cState = ImuI2cState::IDLE;
            }
            return;
        }
    }
}

static inline int16_t decodeInt16LE(const uint8_t* p)
{
    return (int16_t)(((uint16_t)p[0]) | (((uint16_t)p[1]) << 8));
}

static void send_imu_packet_values(unsigned long timestamp,
                                   float yaw, float roll, float pitch,
                                   float ax, float ay, float az,
                                   float gx, float gy, float gz,
                                   float gravx, float gravy, float gravz,
                                   float qw, float qx, float qy, float qz,
                                   uint8_t calibByte, bool hasCalibByte)
{
    char buf[260];
    char* p = buf;
    appendUint32(p, (uint32_t)timestamp); *p++ = ',';
    appendFixed4(p, yaw);   *p++ = ',';
    appendFixed4(p, roll);  *p++ = ',';
    appendFixed4(p, pitch); *p++ = ',';
    appendFixed4(p, ax);    *p++ = ',';
    appendFixed4(p, ay);    *p++ = ',';
    appendFixed4(p, az);    *p++ = ',';
    appendFixed4(p, gx);    *p++ = ',';
    appendFixed4(p, gy);    *p++ = ',';
    appendFixed4(p, gz);    *p++ = ',';
    appendFixed4(p, gravx); *p++ = ',';
    appendFixed4(p, gravy); *p++ = ',';
    appendFixed4(p, gravz); *p++ = ',';
    appendFixed4(p, qw);    *p++ = ',';
    appendFixed4(p, qx);    *p++ = ',';
    appendFixed4(p, qy);    *p++ = ',';
    appendFixed4(p, qz);
    *p++ = '\r';
    *p++ = '\n';
    Serial.write((const uint8_t*)buf, (size_t)(p - buf));

    static int calib_counter = 0;
    if (++calib_counter >= 50) {
        calib_counter = 0;
        uint8_t sys = 0, gyro_cal = 0, accel_cal = 0, mag_cal = 0;
        if (hasCalibByte) {
            sys       = (calibByte >> 6) & 0x03U;
            gyro_cal  = (calibByte >> 4) & 0x03U;
            accel_cal = (calibByte >> 2) & 0x03U;
            mag_cal   = calibByte & 0x03U;
        } else {
            bno.getCalibration(&sys, &gyro_cal, &accel_cal, &mag_cal);
        }
        char cbuf[32];
        char* cp = cbuf;
        const char prefix[] = "# CALIB: ";
        for (size_t i = 0; i < sizeof(prefix) - 1; ++i) *cp++ = prefix[i];
        *cp++ = (char)('0' + sys);       *cp++ = ',';
        *cp++ = (char)('0' + gyro_cal);  *cp++ = ',';
        *cp++ = (char)('0' + accel_cal); *cp++ = ',';
        *cp++ = (char)('0' + mag_cal);
        *cp++ = '\r';
        *cp++ = '\n';
        Serial.write((const uint8_t*)cbuf, (size_t)(cp - cbuf));
    }
}

inline void imu_flush_ready_packet()
{
    if (!g_bImuPacketReady) {
        return;
    }
    g_bImuPacketReady = false;

    const float inv16    = 1.0f / 16.0f;
    const float inv100   = 1.0f / 100.0f;
    const float inv16384 = 1.0f / 16384.0f;

    float gx    = (float)decodeInt16LE(&g_auImuRxBuf[0])  * inv16;
    float gy    = (float)decodeInt16LE(&g_auImuRxBuf[2])  * inv16;
    float gz    = (float)decodeInt16LE(&g_auImuRxBuf[4])  * inv16;

    float yaw   = (float)decodeInt16LE(&g_auImuRxBuf[6])  * inv16;
    float roll  = (float)decodeInt16LE(&g_auImuRxBuf[8])  * inv16;
    float pitch = (float)decodeInt16LE(&g_auImuRxBuf[10]) * inv16;

    float qw    = (float)decodeInt16LE(&g_auImuRxBuf[12]) * inv16384;
    float qx    = (float)decodeInt16LE(&g_auImuRxBuf[14]) * inv16384;
    float qy    = (float)decodeInt16LE(&g_auImuRxBuf[16]) * inv16384;
    float qz    = (float)decodeInt16LE(&g_auImuRxBuf[18]) * inv16384;

    float ax    = (float)decodeInt16LE(&g_auImuRxBuf[20]) * inv100;
    float ay    = (float)decodeInt16LE(&g_auImuRxBuf[22]) * inv100;
    float az    = (float)decodeInt16LE(&g_auImuRxBuf[24]) * inv100;

    float gravx = (float)decodeInt16LE(&g_auImuRxBuf[26]) * inv100;
    float gravy = (float)decodeInt16LE(&g_auImuRxBuf[28]) * inv100;
    float gravz = (float)decodeInt16LE(&g_auImuRxBuf[30]) * inv100;

    uint8_t calibByte = g_auImuRxBuf[33];

    send_imu_packet_values(g_iImuSampleTimestampUs,
                           yaw, roll, pitch,
                           ax, ay, az,
                           gx, gy, gz,
                           gravx, gravy, gravz,
                           qw, qx, qy, qz,
                           calibByte, true);
}


// eit_iq_demodulation ( const_cast<&g_aiSamples[g_iSample_rubbish]>, g_iSamples_useful, g_iSamples_per_cycle);
float eit_iq_demodulation(uint32_t const * sample_array,
                          uint16_t length,
                          uint16_t samples_per_period,
                          bool print_info = false,
                          float * phase_out = nullptr)
{
    float s_cum = 0.0f;
    float i_cum = 0.0f;
    float q_cum = 0.0f;

    if (samples_per_period == g_iSamples_per_cycle && samples_per_period <= g_iSamples_per_cycle_max)
    {
        uint16_t phase_idx = 0;
        for (uint16_t i = 0; i < length; ++i)
        {
            float sample = (float)sample_array[i];
            if (print_info) {
                s_cum += sample;
            }
            i_cum += sample * g_afCosLut[phase_idx];
            q_cum += sample * g_afSinLut[phase_idx];
            if (++phase_idx >= samples_per_period) {
                phase_idx = 0;
            }
        }
    }
    else
    {
        const float inv_spp = 1.0f / (float)samples_per_period;
        for (uint16_t i = 0; i < length; ++i)
        {
            float sample = (float)sample_array[i];
            float omegat = ((float)PI * 2.0f) * ((float)i * inv_spp);
            if (print_info) {
                s_cum += sample;
            }
            i_cum += sample * cosf(omegat);
            q_cum += sample * sinf(omegat);
        }
    }

    const float adc_to_volts = 3.33f / 65536.0f;
    const float scale = adc_to_volts / (float)length;
    (void)s_cum;
    float i_mean = i_cum * scale;
    float q_mean = q_cum * scale;

    float magnitude = 2.0f * sqrtf(i_mean * i_mean + q_mean * q_mean);
    // atan2f preserves the phase quadrant in single-precision FPU math.
    float phase = atan2f(q_mean, i_mean);

    if (phase_out != nullptr)
    {
        *phase_out = phase;
    }

    return magnitude;
}

// Map electrode index to physical pin
// When bMapElectrodesToLines is TRUE:
//  [17 18  19  ..... 32 ]
//  [1  2   3   ..... 16 ]
// When bMapElectrodesToLines is FALSE:
//  [2  4   6   ..... 32 ]
//  [1  3   5   ..... 31 ]
unsigned int transformElectrode(unsigned int electrode) 
{
    if (!g_bMapElectrodesToLines) return electrode;
    unsigned int transformed = (0xF & electrode) * 2;
    if ( electrode & 0x10 ) return transformed + 1;
    return transformed;
}


// Legacy blocking function — retained for backwards compatibility in non-EIT modes.
void sample_and_send_data()
{
    if (!g_bImuConnected) {
        return;
    }
    unsigned long currentTime = micros();

    sensors_event_t event;
    bno.getEvent(&event);
    imu::Vector<3> linearAccel = bno.getVector(Adafruit_BNO055::VECTOR_LINEARACCEL);
    imu::Vector<3> gyro = bno.getVector(Adafruit_BNO055::VECTOR_GYROSCOPE);
    imu::Vector<3> gravity = bno.getVector(Adafruit_BNO055::VECTOR_GRAVITY);
    imu::Quaternion quat = bno.getQuat();

    send_imu_packet_values(currentTime,
                           event.orientation.x, event.orientation.y, event.orientation.z,
                           (float)linearAccel.x(), (float)linearAccel.y(), (float)linearAccel.z(),
                           (float)gyro.x(), (float)gyro.y(), (float)gyro.z(),
                           (float)gravity.x(), (float)gravity.y(), (float)gravity.z(),
                           (float)quat.w(), (float)quat.x(), (float)quat.y(), (float)quat.z(),
                           0, false);
}

void collect_eit_frame()
{
    // --- Define Sensing Electrodes ---
    unsigned int senseAElectrode1 = 2, senseBElectrode1 = 3; // Channel 1
    unsigned int senseAElectrode2 = 4, senseBElectrode2 = 5; // Channel 2

    // --- Start Impedance Channel 1 DMA into g_aiSamples ---
    senseAMux.select((ADG732::Channel) transformElectrode(senseAElectrode1));
    senseBMux.select((ADG732::Channel) transformElectrode(senseBElectrode1));
    adc_start_samples(g_aiSamples, g_iSamples);
    while (g_bWaitForResults) {
        imu_poll_step();
    }

    // --- Start Impedance Channel 2 DMA into g_aiSamples2 immediately ---
    senseAMux.select((ADG732::Channel) transformElectrode(senseAElectrode2));
    senseBMux.select((ADG732::Channel) transformElectrode(senseBElectrode2));
    adc_start_samples(g_aiSamples2, g_iSamples);

    // Overlap Channel 1 demodulation with Channel 2 ADC+DMA capture
    g_fImpedanceMagnitude1 = eit_iq_demodulation(
        const_cast<uint32_t const *>(&g_aiSamples[g_iSample_rubbish]),
        g_iSamples_useful,
        g_iSamples_per_cycle,
        false,
        const_cast<float *>(&g_fImpedancePhase1));

    while (g_bWaitForResults) {
        imu_poll_step();
    }

    g_fImpedanceMagnitude2 = eit_iq_demodulation(
        const_cast<uint32_t const *>(&g_aiSamples2[g_iSample_rubbish]),
        g_iSamples_useful,
        g_iSamples_per_cycle,
        false,
        const_cast<float *>(&g_fImpedancePhase2));

    // --- Stream EIT Data Immediately ---
    // Format: timestamp_us,mag1,mag2,phase1_rad,phase2_rad
    unsigned long currentTime = micros();
    send_eit_packet(currentTime,
                    g_fImpedanceMagnitude1, g_fImpedanceMagnitude2,
                    g_fImpedancePhase1, g_fImpedancePhase2);
}
