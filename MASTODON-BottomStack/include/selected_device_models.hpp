#pragma once

//
// ==========================================================
// ReRAM
// ==========================================================
//

#if defined(Academic_ReRAM_A)

    #include "device_models/device_Academic_ReRAM_A.hpp"

#elif defined(Academic_ReRAM_B)

    #include "device_models/device_Academic_ReRAM_B.hpp"

#elif defined(Commercial_ReRAM_C)

    #include "device_models/device_Commercial_ReRAM_C.hpp"

#elif defined(Commercial_ReRAM_C_1ns)

    #include "device_models/device_Commercial_ReRAM_C_1ns.hpp"

#else

#error "No ReRAM model selected."

#endif


//
// ==========================================================
// MTJ
// ==========================================================
//

#if defined(Academic_MTJ_A)

    #include "device_models/device_Academic_MTJ_A.hpp"

#elif defined(Academic_MTJ_B)

    #include "device_models/device_Academic_MTJ_B.hpp"

#elif defined(Academic_MTJ_B_1ns)

    #include "device_models/device_Academic_MTJ_B_1ns.hpp"

#else

#error "No MTJ model selected."

#endif


//
// ==========================================================
// PCM
// ==========================================================
//

#if defined(Academic_PCM_A)

    #include "device_models/device_Academic_PCM_A.hpp"

#else

#error "No PCM model selected."

#endif