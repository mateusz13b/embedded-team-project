/**
  ******************************************************************************
  * @file    app_x-cube-ai.c
  * @author  STM32Cube AI Studio code generator
  * @brief   AI program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */


#ifdef __cplusplus
 extern "C" {
#endif

/* Dependencies --------------------------------------------------------------*/

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <inttypes.h>
#include <string.h>
#include "app_x-cube-ai.h"
#include "bsp_ai.h"
#include "stai.h"
#include "aiTestUtility.h"

/* USER CODE BEGIN includes */
#include <math.h>

#define AI_IN_FRAMES     61u
#define AI_IN_BINS       SPEC_BINS /* 257 */
#define AI_IN_SCALE      0.0178314708173275f
#define AI_IN_ZERO_POINT (-128)




 __attribute__((weak)) UART_HandleTypeDef huart3;
 volatile voice_cmd_t g_last_cmd = CMD_NOISE;

 static int16_t  frame[SPEC_N];
 static float    spec[SPEC_BINS];
 static uint32_t frame_fill = 0;
 static uint32_t frame_idx  = 0;
 static uint8_t  recording  = 0;


 static int8_t quantize_s8(float x)
 {
     float q = (x / AI_IN_SCALE) + (float)AI_IN_ZERO_POINT;
     if (q > 127.0f)  return 127;
     if (q < -128.0f) return -128;
     return (int8_t)lroundf(q);
 }
/* USER CODE END includes */

/* Storage -------------------------------------------------------------------*/

#if defined ( __ICCARM__ )
#define AI_FLASH   _Pragma("location=\"AI_FLASH\"")
#define AI_DTCMRAM   _Pragma("location=\"AI_DTCMRAM\"")
#define AI_RAM_D1   _Pragma("location=\"AI_RAM_D1\"")
#define AI_EXTFLASH   _Pragma("location=\"AI_EXTFLASH\"")
#define AI_EXTERNAL_SDRAM   _Pragma("location=\"AI_EXTERNAL_SDRAM\"")
#elif defined ( __ARMCC_VERSION ) && ( __ARMCC_VERSION >= 6010050 )
/* Arm Compiler 6 keeps a variable placed in a named section in an initialised (RW) section, even without
 * initializer, unless the section name starts with ".bss.": the buffer would then have content in the image
 * and be restored by the C library start-up from a RAM load region that a power-down erases. */
#define AI_FLASH   __attribute__((section(".AI_FLASH")))
#define AI_DTCMRAM   __attribute__((section(".bss.AI_DTCMRAM")))
#define AI_RAM_D1   __attribute__((section(".bss.AI_RAM_D1")))
#define AI_EXTFLASH   __attribute__((section(".AI_EXTFLASH")))
#define AI_EXTERNAL_SDRAM   __attribute__((section(".AI_EXTERNAL_SDRAM")))
#elif defined ( __CC_ARM ) || ( __GNUC__ )
#define AI_FLASH   __attribute__((section(".AI_FLASH")))
#define AI_DTCMRAM   __attribute__((section(".AI_DTCMRAM")))
#define AI_RAM_D1   __attribute__((section(".AI_RAM_D1")))
#define AI_EXTFLASH   __attribute__((section(".AI_EXTFLASH")))
#define AI_EXTERNAL_SDRAM   __attribute__((section(".AI_EXTERNAL_SDRAM")))
#endif
/* Input defs ----------------------------------------------------------------*/

/**STAI_ALIGNED(32)
static uint8_t data_in_1[STAI_NETWORK_IN_1_SIZE_BYTES];

// Array to store the data of the input tensor
stai_ptr data_ins[] = {
	data_in_1
};
*/
/* Output defs ---------------------------------------------------------------*/

/**STAI_ALIGNED(32)
static uint8_t data_out_1[STAI_NETWORK_OUT_1_SIZE_BYTES];

// c-array to store the data of the output tensor
stai_ptr data_outs[] = {
	data_out_1
};
*/
/* Global byte buffer to save instantiated C-model network context */
STAI_NETWORK_CONTEXT_DECLARE(network_context, STAI_NETWORK_CONTEXT_SIZE)

/* Activations buffers -------------------------------------------------------*/
STAI_ALIGNED(32)
AI_DTCMRAM
static uint8_t DTCMRAM[STAI_NETWORK_ACTIVATION_1_SIZE_BYTES];

/* Global c-array to handle the activations buffer */
stai_ptr data_activations[] = { DTCMRAM };

STAI_ALIGNED(32) static uint8_t states_1[4];
stai_ptr data_states[] = {
		states_1
};

/* Array of pointer to manage the model's input/output tensors */
static stai_size in_length, out_length;
static stai_ptr stai_input[STAI_NETWORK_IN_NUM];
static stai_ptr stai_output[STAI_NETWORK_OUT_NUM];

/* Runtime -------------------------------------------------------------------*/

/*
 * Bootstrap
 */
int aiInit(void) {
  stai_return_code ret_code;
  /* 1: Initialize runtime library */
  ret_code = stai_runtime_init();

  /* 2: Initialize network model context */
  ret_code = user_stai_network_init(network_context);
  /* 3: Set network activations buffers */
  ret_code = stai_network_set_activations(network_context, data_activations, STAI_NETWORK_ACTIVATIONS_NUM);


  /* 4: Update the AI input/output buffers */
  /** Set network input/output buffers
    * If the model uses no-inputs-allocation or no-outputs-allocation, the addresses of the input/output buffers
    * must be set before running the inference.
    * See https://stedgeai-dc.com/assets/embedded-docs/embedded_client_stai_api.html#ref_api_set_io
    * for more details
    */

  // current model uses allocate-inputs, use this part to overwrite the addresses of the input buffers
  /**
  ret_code = stai_network_set_inputs(network_context, data_ins, STAI_NETWORK_IN_NUM);
   */
  // current model uses allocate-outputs, use this part to overwrite the addresses of the output buffers
  /**
  ret_code = stai_network_set_outputs(network_context, data_outs, STAI_NETWORK_OUT_NUM);
   */

  ret_code = stai_network_get_inputs(network_context, stai_input, &in_length);

  ret_code = stai_network_get_outputs(network_context, stai_output, &out_length);

  return 0;
}

int aiDeinit(void) {
  stai_return_code ret_code;

  /* 1: Deinitialize network model context */
  ret_code = stai_network_deinit(network_context);

  /* 2: Deinitialize runtime library */
  ret_code = stai_runtime_deinit();

  return 0;
}

/*
 * Run inference
 */


stai_return_code aiRun() {
  stai_return_code ret_code;

  /** Profiling code to calculate the inference time of the model. You can remove it if not needed */
  static uint32_t inference_nb = 0;
  static uint32_t total_cycles = 0;
  uint32_t start_tick, end_tick, end_dwt = 0;
  struct dwtTime t;
  cyclesCounterInit();

  LC_PRINT("---- Inference number %" PRIu32 " ----\r\n", inference_nb);
  LC_PRINT("Results for network \"%s\"\r\nRunning...\r\n", STAI_NETWORK_MODEL_NAME);
  cyclesCounterStart();
  start_tick = HAL_GetTick();


  /* Perform the inference */
  ret_code = stai_network_run(network_context, STAI_MODE_SYNC);
  if (ret_code != STAI_SUCCESS) {
      ret_code = stai_network_get_error(network_context);
      LC_PRINT("Inference failed with error code %s\r\n", stai_get_return_code_name(ret_code));
  };
  /** End of inference */

  /** Continue profiling */
  end_dwt = cyclesCounterEnd();
  total_cycles += end_dwt;
  end_tick = HAL_GetTick();
  dwtCyclesToTime(end_dwt, &t);

  LC_PRINT(" duration DWT    : %d.%03d ms\r\n", t.s * 1000 + t.ms, t.us);
  LC_PRINT(" duration SysTick: %" PRIu32" ms\r\n", end_tick - start_tick);
  LC_PRINT(" CPU cycles      : %" PRIu32 "\r\n", end_dwt);
  LC_PRINT(" CPU cycles (avg): %" PRIu32 "\r\n", total_cycles / ++inference_nb);
  LC_PRINT(" Sleep for 5s...\r\n");

  return ret_code;
}

/* Hooks ---------------------------------------------------------------------*/

int acquire_and_process_data()
{
  /* USER CODE BEGIN acquire_and_process_data */
  /* fill the inputs of the c-model
  for (int idx=0; idx < STAI_NETWORK_IN_NUM; idx++ )
  {
      stai_input[idx] = ....
  }

  */
	int8_t *in_buf = (int8_t *)stai_input[0];
	  if (in_buf == NULL || in_length < (AI_IN_FRAMES * AI_IN_BINS)) {
	      return -1;
	  }

	  if (audio_button_pressed() && !recording) {
	      recording  = 1;
	      frame_fill = 0;
	      frame_idx  = 0;
	  }

	  if (!recording) {
	      return 1;
	  }

	  const int16_t *blk = audio_poll();
	  if (!blk) {
	      return 1;
	  }

	  uint32_t copy_n = AUDIO_BLOCK;
	  if (frame_fill + copy_n > SPEC_N) {
	      copy_n = SPEC_N - frame_fill;
	  }
	  memcpy(&frame[frame_fill], blk, copy_n * sizeof(int16_t));
	  frame_fill += copy_n;

	  if (frame_fill < SPEC_N) {
	      return 1;
	  }

	  frame_fill = 0;
	  spectro_frame(frame, spec);

	  for (uint32_t k = 0; k < AI_IN_BINS; k++) {
	      in_buf[frame_idx * AI_IN_BINS + k] = quantize_s8(spec[k]);
	  }
	  frame_idx++;

	  if (frame_idx < AI_IN_FRAMES) {
	      return 1;
	  }

	  frame_idx = 0;
	  recording = 0;
	  return 0;
  /* USER CODE END acquire_and_process_data */
}

int post_process()
{
  /* USER CODE BEGIN post_process */
  /* process the predictions
  for (int idx=0; idx < STAI_NETWORK_OUT_NUM; idx++ )
  {
      stai_output[idx] = ....
  }

  */
	const int num_classes = 5;
	  const int8_t *out_buf = (const int8_t *)stai_output[0];
	  if (out_buf == NULL) {
	      g_last_cmd = CMD_NOISE;
	      return -1;
	  }

	  int best_idx = 0;
	  int8_t best_val = out_buf[0];

	  for (int i = 1; i < num_classes; i++) {
	      if (out_buf[i] > best_val) {
	          best_val = out_buf[i];
	          best_idx = i;
	      }
	  }

	  const int8_t min_confidence = 20;
	  if (best_val < min_confidence) {
	      g_last_cmd = CMD_NOISE;
	      return 0;
	  }

	  g_last_cmd = (voice_cmd_t)best_idx;
	  return 0;
	  /* USER CODE END post_process */
}





/*
 * Example of main loop function
 */
void main_loop() {
  /* USER CODE BEGIN main_loop */
  while (1) {
    /* 1 - Acquire, pre-process and fill the input buffers */
    acquire_and_process_data();

    /* 2 - Call inference engine */
    aiRun();

    /* 3 - Post-process the predictions */
    post_process();
  }
  /* USER CODE END main_loop */
}

/* AI Application lifecycle ----------------------------------------------------------*/
void STM32CubeAI_Studio_AI_Init(void)
{
    aiInit();
    /* USER CODE BEGIN init */

    /* USER CODE END init */
}

void STM32CubeAI_Studio_AI_Process(void)
{
    main_loop();
}

void STM32CubeAI_Studio_AI_Deinit(void)
{
    aiDeinit();
}

#ifdef __cplusplus
}
#endif
