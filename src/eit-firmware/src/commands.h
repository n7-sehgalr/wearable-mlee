void LOG(char const str[])
{
    Serial.print(str);
}

void LOG(String const & str)
{
    Serial.print(str);
}
void LOG(uint16_t v)
{
    Serial.print(v);
}
void LOG(int16_t v)
{
    Serial.print(v);
}
void LOG(uint32_t v)
{
    Serial.print(v);
}
void LOG(int32_t v)
{
    Serial.print(v);
}
void LOG(float v)
{
    Serial.print(v);
}

void LOG(Mode m)
{
    Serial.print(getModeLabels(m));
    Serial.print(" ["); Serial.print(m); Serial.print(']');
}
void LOG(DACMode m)
{
    Serial.print(getDACModeLabel(m));
    Serial.print(" ["); Serial.print(m); Serial.print(']');
}

void SL()
{
    LOG("\r\n# ");
}

template <typename T>
T bound(T value, T min, T max) 
{
  return ( value < min ) ? min : ( ( value > max ) ? max : value ); 
}

void deviceInfo()
{
    SL();
    SL(); LOG(" " DEVICE_NAME " ( v" FIRMWARE_VERSION " )");
    SL(); LOG(" DEBUG BUILD ");
    SL();
}

template <typename Enum, typename Type = typename Enum::Type >
bool getDirectE(String const & name, String const & match, String const & match_to, Type & value)
{
    if (match != match_to) return false;
    SL(); LOG(name); LOG(": "); LOG(value); LOG("\r\n");
    return true;
}

bool getDirect(String const & name, String const & match, String const & match_to, uint16_t & value)
{
    if (match != match_to) return false;
    SL(); LOG(name); LOG(": "); LOG(value); LOG("\r\n");
    return true;
}

bool getDirect(String const & name, String const & match, String const & match_to, uint32_t & value)
{
    if (match != match_to) return false;
    SL(); LOG(name); LOG(": "); LOG(value); LOG("\r\n");
    return true;
}

bool getDirect(String const & name, String const & match, String const & match_to, float & value)
{
    if (match != match_to) return false;
    SL(); LOG(name); LOG(": "); LOG(value); LOG("\r\n");
    return true;
}

bool getDirect(String const & name, String const & match, String const & match_to, bool & value)
{
    if (match != match_to) return false;
    SL(); LOG(name); LOG(": "); LOG(value ? "true" : "false"); LOG("\r\n");
    return true;
}

template <typename Enum, typename Type = typename Enum::Type >
bool setDirectE(String const & name, String const & match, String const & match_to, String const & new_value, Type & value)
{
    if (match != match_to) return false;
    value = (Type) bound<uint32_t>(atoi(new_value.c_str()), (uint32_t) Enum::_MIN, (uint32_t) Enum::_MAX);
    SL(); LOG(name); LOG(": "); LOG(value); LOG("\r\n");
    return true;
}

bool setDirect(String const & name, String const & match, String const & match_to, String const & new_value, uint32_t & value, uint32_t min, uint32_t max)
{
    if (match != match_to) return false;
    value = bound<uint32_t>(atoi(new_value.c_str()), min, max);
    SL(); LOG(name); LOG(": "); LOG(value); LOG("\r\n");
    return true;
}

bool setDirect(String const & name, String const & match, String const & match_to, String const & new_value, bool & value)
{
    if (match != match_to) return false;
    value = ((new_value == "true") || (new_value == "1")) ? true : false;
    SL(); LOG(name); LOG(": "); LOG(value ? "true" : "false"); LOG("\r\n");
    return true;
}


void possibleValues(bool get = true)
{
    LOG("Possible values : ");
    if (get) LOG("all, ");
    LOG("dacMode, ");
    LOG("delay, ");
    LOG("dist, ");
    LOG("eitInterval, ");
    LOG("electrodes, ");
    LOG("inputGainResistor1, ");
    LOG("inputGainResistor2, ");
    LOG("mode, ");
    LOG("outputGainResistor, ");
    LOG("sampleCycles, ");
    LOG("samplesPerCycle, ");
    LOG("sampleRubbish, ");
    LOG("mapToLines, ");
    if (get) LOG("imuConnected, ");
    LOG("imucal, ");
    LOG("\r\n");
}

bool getUsage() {
    SL(); LOG("Usage : get valueName\r\n");
    possibleValues();
    return true;
}

bool setUsage() {
    SL(); LOG("Usage : set valueName value\r\n");
    possibleValues(false);
    return true;
}

bool unknownValue(String const & val)
{
    SL(); LOG(val); LOG(" not valid!\r\n");
    possibleValues();
    return true;
}


bool possibleCommands()
{
    SL(); LOG("Possible commands : ");
    LOG("stop, start, set, get, help, calibrate");
    LOG("\r\n");
    return true;
}


bool unknownCommand(String const & cmd)
{
    SL(); LOG("Command '");LOG(cmd); LOG("' not valid!\r\n");
    possibleCommands();
    return true;
}


bool getAll(String const & match_to)
{
    if (match_to != "all") return false;
    SL();
    SL();LOG("mode"             ); LOG(": ");  LOG(g_eMode                   );
    SL();LOG("dacMode"          ); LOG(": ");  LOG(g_eDACMode                );
    SL();
    SL();LOG("delay"             ); LOG(": "); LOG(g_iDelay_ms               ); LOG(" ms");
    SL();LOG("dist"              ); LOG(": "); LOG(g_iDrivingDist                   );
    SL();LOG("electrodes"        ); LOG(": "); LOG(g_iElectrodes             );
    SL();LOG("inputGainResistor1"); LOG(": "); LOG(g_iInputGainResistor1_ohms); LOG(" ohms");
    SL();LOG("inputGainResistor2"); LOG(": "); LOG(g_iInputGainResistor2_ohms); LOG(" ohms");
    SL();LOG("outputGainResistor"); LOG(": "); LOG(g_iOutputGainResistor_ohms); LOG(" ohms");
    SL();LOG("sampleCycles"      ); LOG(": "); LOG(g_iSample_cycles          );
    SL();LOG("samplesPerCycle"   ); LOG(": "); LOG(g_iSamples_per_cycle      );
    SL();LOG("sampleRubbish"     ); LOG(": "); LOG(g_iSample_rubbish         );
    SL();LOG("mapToLines"        ); LOG(": "); LOG(g_bMapElectrodesToLines ? "true" : "false" );
    SL();
    SL();LOG("adcFrequency"      ); LOG(": "); LOG(g_iADC_frequency          ); LOG(" Hz");
    SL();LOG("run"               ); LOG(": "); LOG(g_bRun ? "true" : "false" );
    SL();LOG("samples"           ); LOG(": "); LOG(g_iSamples                );
    SL();LOG("samplesUseful"     ); LOG(": "); LOG(g_iSamples_useful         );
    SL();LOG("targetFrequency"   ); LOG(": "); LOG(g_iTarget_frequency       ); LOG(" Hz");
    SL();LOG("targetPeriod"      ); LOG(": "); LOG(g_iTarget_period_us       ); LOG(" μs");
    SL();
    SL();LOG("dacPoints"         ); LOG(": "); LOG(g_iDAC_points             );
    SL();LOG("pdbCycleLength"    ); LOG(": "); LOG(g_iPDB_cycleLength        );
    SL();LOG("dacTriggerInterval"); LOG(": "); LOG(g_iDAC_trigger_interval   );
    SL();LOG("pdbMod"            ); LOG(": "); LOG(g_iPDB_mod                );
    SL();LOG("eitInterval"       ); LOG(": "); LOG(g_iEitInterval_us         ); LOG(" us");
    SL();LOG("imuConnected"      ); LOG(": "); LOG(g_bImuConnected ? "true" : "false");

    return true;
}

bool getIMUCal(String const & match_to)
{
    if (match_to != "imucal") return false;

    // Fetch the latest calibration status from the sensor.
    bno.getCalibration(&system_cal, &gyro_cal, &accel_cal, &mag_cal);

    // Send the status back to the computer for display.
    SL(); LOG("IMU CALIBRATION: ");
    LOG("Sys=");   LOG((uint16_t)system_cal);
    LOG(" Gyro=");  LOG((uint16_t)gyro_cal);
    LOG(" Accel="); LOG((uint16_t)accel_cal);
    LOG(" Mag=");   LOG((uint16_t)mag_cal);
    LOG("\r\n");

    return true;
}

bool getCalOffsets(String const & match_to)
{
    if (match_to != "caloffsets") return false;

    adafruit_bno055_offsets_t offsets;
    bno.getSensorOffsets(offsets);
    SL(); LOG("CALIBRATION OFFSETS: ");
    LOG("Accel: "); LOG(offsets.accel_offset_x); LOG(","); LOG(offsets.accel_offset_y); LOG(","); LOG(offsets.accel_offset_z); LOG(" ");
    LOG("Mag: "); LOG(offsets.mag_offset_x); LOG(","); LOG(offsets.mag_offset_y); LOG(","); LOG(offsets.mag_offset_z); LOG(" ");
    LOG("Gyro: "); LOG(offsets.gyro_offset_x); LOG(","); LOG(offsets.gyro_offset_y); LOG(","); LOG(offsets.gyro_offset_z); LOG(" ");
    LOG("Radius: "); LOG(offsets.accel_radius); LOG(","); LOG(offsets.mag_radius);
    LOG("\r\n");

    return true;
}

bool calibrateCommand(String const & command, String const & arguments) 
{
    if (command != "calibrate") return false;

    if (arguments == "load") {
        // The desktop app handles 'load' by sending 'calibrate set ...'
        // We just print a request
        SL(); LOG("CALIBRATION_LOAD_REQUEST\r\n");
        return true;
    }

    if (!g_bImuConnected) {
        if (arguments.startsWith("set ")) {
            SL(); LOG("CALIBRATION LOAD FAILED: No BNO055 detected\r\n");
        } else {
            SL(); LOG("CALIBRATION FAILED: No BNO055 detected\r\n");
        }
        return true;
    }

    // Ensure non-blocking I2C2 state machine is idle before Wire2/bno calls
    imu_abort_if_busy();
    
    if (arguments == "save") {
        uint8_t sys, gyro, accel, mag;
        bno.getCalibration(&sys, &gyro, &accel, &mag);
        if (sys == 3 && gyro == 3 && accel == 3 && mag == 3) {
            adafruit_bno055_offsets_t offsets;
            if (!bno.getSensorOffsets(offsets)) {
                SL(); LOG("CALIBRATION FAILED: BNO055 offsets are not available\r\n");
                return true;
            }
            SL(); LOG("CALIB_OFFSETS:");
            LOG(offsets.accel_offset_x); LOG(","); LOG(offsets.accel_offset_y); LOG(","); LOG(offsets.accel_offset_z); LOG(",");
            LOG(offsets.gyro_offset_x); LOG(","); LOG(offsets.gyro_offset_y); LOG(","); LOG(offsets.gyro_offset_z); LOG(",");
            LOG(offsets.mag_offset_x); LOG(","); LOG(offsets.mag_offset_y); LOG(","); LOG(offsets.mag_offset_z); LOG(",");
            LOG(offsets.accel_radius); LOG(","); LOG(offsets.mag_radius); LOG("\r\n");
            SL(); LOG("CALIBRATION SAVED\r\n");
        } else {
            SL(); LOG("CALIBRATION FAILED: All subsystems must be at level 3\r\n");
        }
        return true;
    } else if (arguments.startsWith("set ")) {
        // e.g. calibrate set 1,2,3,4,5,6,7,8,9,10,11
        String data = arguments.substring(4);
        adafruit_bno055_offsets_t offsets;
        
        // Parse exactly 11 comma-separated values.
        int pos = 0;
        int nextPos;
        int16_t vals[11] = {0};
        for (int i=0; i<11; i++) {
            nextPos = data.indexOf(',', pos);
            if (nextPos == -1 && i < 10) {
                SL(); LOG("CALIBRATION LOAD FAILED: expected 11 offsets\r\n");
                return true;
            }
            vals[i] = data.substring(pos, nextPos == -1 ? data.length() : nextPos).toInt();
            pos = nextPos == -1 ? data.length() : nextPos + 1;
        }
        
        offsets.accel_offset_x = vals[0]; offsets.accel_offset_y = vals[1]; offsets.accel_offset_z = vals[2];
        offsets.gyro_offset_x = vals[3];  offsets.gyro_offset_y = vals[4];  offsets.gyro_offset_z = vals[5];
        offsets.mag_offset_x = vals[6];   offsets.mag_offset_y = vals[7];   offsets.mag_offset_z = vals[8];
        offsets.accel_radius = vals[9];   offsets.mag_radius = vals[10];
        
        bno.setSensorOffsets(offsets);
        SL(); LOG("CALIBRATION LOADED\r\n");
        return true;
    }
    return false;
}


bool getConfigCommand(String const & command, String const & arguments) 
{
    if ( command != "get" ) return false;
    
    if(arguments.length() == 0 ) return getUsage();

    return getAll(arguments)
    || getIMUCal(arguments)
    || getCalOffsets(arguments)
    || getDirectE<Modes>("mode"      , "mode"              , arguments, g_eMode                   )
    || getDirectE<DACModes>("dacMode", "dacmode"           , arguments, g_eDACMode                )

    || getDirect("delay"             , "delay"             , arguments, g_iDelay_ms               )
    || getDirect("dist"              , "dist"              , arguments, g_iDrivingDist                   )
    || getDirect("electrodes"        , "electrodes"        , arguments, g_iElectrodes             )
    || getDirect("inputGainResistor1", "inputgainresistor1", arguments, g_iInputGainResistor1_ohms)
    || getDirect("inputGainResistor2", "inputgainresistor2", arguments, g_iInputGainResistor2_ohms)
    || getDirect("outputGainResistor", "outputgainresistor", arguments, g_iOutputGainResistor_ohms)
    || getDirect("sampleCycles"      , "samplecycles"      , arguments, g_iSample_cycles          )
    || getDirect("samplesPerCycle"   , "samplespercycle"   , arguments, g_iSamples_per_cycle      )
    || getDirect("sampleRubbish"     , "samplerubbish"     , arguments, g_iSample_rubbish         )
    || getDirect("mapToLines"        , "mapToLines"        , arguments, g_bMapElectrodesToLines            )

    || getDirect("adcFrequency"      , "adcfrequency"      , arguments, g_iADC_frequency          )
    || getDirect("run"               , "run"               , arguments, g_bRun                    )
    || getDirect("samples"           , "samples"           , arguments, g_iSamples                )
    || getDirect("samplesUseful"     , "samplesuseful"     , arguments, g_iSamples_useful         )
    || getDirect("targetFrequency"   , "targetfrequency"   , arguments, g_iTarget_frequency       )
    || getDirect("targetPeriod"      , "targetperiod"      , arguments, g_iTarget_period_us       )


    || getDirect("dacPoints"         , "dacPoints"         , arguments, g_iDAC_points             )
    || getDirect("pdbCycleLength"    , "pdbcyclelength"    , arguments, g_iPDB_cycleLength        )
    || getDirect("dacTriggerInterval", "dactriggerinterval", arguments, g_iDAC_trigger_interval   )
    || getDirect("pdbMod"            , "pdbmod"            , arguments, g_iPDB_mod                )
    || getDirect("eitInterval"       , "eitinterval"       , arguments, g_iEitInterval_us         )
    || getDirect("imuConnected"      , "imuconnected"      , arguments, g_bImuConnected           )

    || unknownValue(arguments);
}

bool setConfigCommand(String const & command, String const & arguments) 
{
    if ( command != "set" ) return false;

    auto tok = arguments.indexOf(" ");
    
    if(tok == -1) return setUsage();

    auto arg1 = arguments.substring(0, tok);
    auto arg2 = (tok >= arguments.length()) ? "" : arguments.substring(tok+1);

    if((arg1.length() == 0) || (arg2.length() == 0)) return setUsage();
        0
     || setDirectE<Modes>("mode"      , "mode"              , arg1, arg2, g_eMode                   )
     || setDirectE<DACModes>("dacMode", "dacmode"           , arg1, arg2, g_eDACMode                )
     || setDirect("delay"             , "delay"             , arg1, arg2, g_iDelay_ms               , g_iDelay_min_ms               , g_iDelay_max_ms)
     || setDirect("dist"              , "dist"              , arg1, arg2, g_iDrivingDist                   , 1                             , g_iElectrodes/2)
     || setDirect("eitInterval"       , "eitinterval"       , arg1, arg2, g_iEitInterval_us         , g_iEitInterval_min_us         , g_iEitInterval_max_us)
     || setDirect("electrodes"        , "electrodes"        , arg1, arg2, g_iElectrodes             , g_iElectrodes_min             , g_iElectrodes_max)
     || setDirect("inputGainResistor1", "inputgainresistor1", arg1, arg2, g_iInputGainResistor1_ohms, g_iInputGainResistor_min_ohms , g_iInputGainResistor_max_ohms)
     || setDirect("inputGainResistor2", "inputgainresistor2", arg1, arg2, g_iInputGainResistor2_ohms, g_iInputGainResistor_min_ohms , g_iInputGainResistor_max_ohms)
     || setDirect("outputGainResistor", "outputgainresistor", arg1, arg2, g_iOutputGainResistor_ohms, g_iOutputGainResistor_min_ohms, g_iOutputGainResistor_max_ohms)
     || setDirect("sampleCycles"      , "samplecycles"      , arg1, arg2, g_iSample_cycles          , g_iSample_cycles_min          , g_iSample_cycles_max)
     || setDirect("samplesPerCycle"   , "samplespercycle"   , arg1, arg2, g_iSamples_per_cycle      , g_iSamples_per_cycle_min      , g_iSamples_per_cycle_max)
     || setDirect("sampleRubbish"     , "samplerubbish"     , arg1, arg2, g_iSample_rubbish         , g_iSample_rubbish_min         , g_iSample_rubbish_max)
     || setDirect("mapToLines"        , "mapToLines"        , arg1, arg2, g_bMapElectrodesToLines             )
     || unknownValue(arg1);

    recalculateGlobals();
    recalulatePeripherals();

    return true;
}


bool helpCommand(String const & command, String const & arguments) 
{
    if (( command != "help" ) && ( command != "?" )) return false;
    deviceInfo();
    return possibleCommands();
}


bool runCommand(String const & command, String const & arguments) 
{
    if ( ( command == "start" )  || ( command == "run" ) )
    {
        g_bRun = true;
    }
    else if ( command == "stop" )
    {
        g_bRun = false;
    }
    else
    {
        return false;
    }

    return true;
}



bool processCommands()
{
    // Non-blocking line accumulator: drains available bytes without delaying EIT.
    static char s_cmdBuf[192];
    static uint8_t s_cmdLen = 0;

    bool lineComplete = false;
    while (Serial.available() > 0) {
        int c = Serial.read();
        if (c < 0) break;
        if (c == '\n' || c == '\r') {
            if (s_cmdLen > 0) {
                lineComplete = true;
                break;
            }
        } else if (s_cmdLen < (uint8_t)(sizeof(s_cmdBuf) - 1U)) {
            s_cmdBuf[s_cmdLen++] = (char)c;
        }
    }

    if (!lineComplete) {
        return false;
    }

    s_cmdBuf[s_cmdLen] = '\0';
    s_cmdLen = 0;

    String commandString = String(s_cmdBuf).toLowerCase().trim();

    Serial.print("\r\n");

    // Extract command and arguments
    auto tok = commandString.indexOf(" "); // Everything before the first space is the command, and everything after are the arguments
    auto command = commandString.length() == 0 ? "" : commandString.substring(0, (tok == -1) ? commandString.length() : tok);
    auto arguments = (tok == -1) ? "" : commandString.substring(tok+1);

    // Execute the command
    //  Try each command in order, until we find one that works
    bool res = helpCommand(command, arguments)
            || setConfigCommand(command, arguments)
            || getConfigCommand(command, arguments)
            || runCommand(command, arguments)
            || calibrateCommand(command, arguments)
            || unknownCommand(command);

    Serial.print("\r\n");

    return res;
}
