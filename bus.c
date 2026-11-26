/* Copyright (c) 2026, Systems and Standards Group, Institute of Energy Conversion, University of Delaware */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include "msleep.h"
#include "lincp-emu.h"
#include <sys/mman.h>
#include <sys/stat.h>        /* For mode constants */
#include <fcntl.h>           /* For O_* constants */
#include <unistd.h>
#include <time.h>
#include <signal.h>

#define MAX_LOG_NAME 50
#define MAX_TIME_STRING 50

char * schedule_strings[] = { "LI0_LIN_NULL_SCHEDULE", "LI0_GOTO_SLEEP_SCHEDULE", "LI0_Ver", "LI0_Init", "LI0_Op", "LI0_Op3", "LI0_Op252" };

//The LDF schedule tables (J3068-2.ldf; J3068-1.ldf has the same less Op252): slot order and delay. Used only to
//time-stamp the .asc log, so that it shows the nominal LIN timing; the emulator itself copies a whole schedule
//pass at once every sleep_time ms.
typedef struct { uint8_t frame; uint8_t delay_ms; } asc_slot_t;
static const asc_slot_t asc_slots_ver[]   = {{0,11}, {1,11}, {11,11}, {12,11}};
static const asc_slot_t asc_slots_init[]  = {{2,10}, {3,11}, {5,10}, {6,11}, {7,10}, {8,11}, {9,10}, {11,10}, {12,11}};
static const asc_slot_t asc_slots_op[]    = {{2,10}, {3,11}, {4,10}, {11,11}, {12,10}};
static const asc_slot_t asc_slots_op3[]   = {{2,10}, {3,11}, {4,10}, {11,11}, {12,10}, {16,10}, {15,10}};
static const asc_slot_t asc_slots_op252[] = {{2,10}, {3,11}, {16,10}, {15,10}, {21,10}, {22,10}, {23,10}, {24,10}, {25,10},
                                             {2,10}, {3,11}, {16,10}, {15,10}, {21,10}, {22,10}, {23,10}, {24,10}, {25,10},
                                             {4,10}, {11,10}, {12,10}};
#define ASC_FRAME_TIME 0.007073   //header + 8 data bytes + checksum at 19.2 kbit/s, as print_LIN_record() assumes

FILE * log_file;
FILE * asc_file;
FILE * uart_file;

void clean_up(int sig)
{
  (void)sig;
#ifdef GENERATE_TEXT_LOG
  fclose(log_file);
#endif

#ifdef GENERATE_ASC_LOG
  fprintf(asc_file, "End TriggerBlock\n");
  fclose(asc_file);
#endif
  exit(0);


#ifdef GENERATE_UART_LOG
  fclose(uart_file);
#endif
}

int main(int argc, char **argv)  {
  int sleep_time = 100;
  long int loop_number = 0;
  long int evToSe_miss = -1;
  long int seToEv_miss = -1;
  double ref_time = 0;

  if (argc > 1) {
    int temp;
    if (sscanf(argv[1], "%d", &temp))  {
      sleep_time = temp;
    }
  }
  if (argc == 4) {
    int temp;
    if (sscanf(argv[2], "%d", &temp))  {
      evToSe_miss = temp;
    } else exit(1);
    if (sscanf(argv[3], "%d", &temp))  {
      seToEv_miss = temp;
    } else exit(1);
  }

  char log_name[MAX_LOG_NAME];
  char asc_name[MAX_LOG_NAME];
  char uart_name[MAX_LOG_NAME];
  char time_string[MAX_TIME_STRING];
  time_t time_int = time(NULL);
  strftime(log_name, MAX_LOG_NAME, "LIN-CP_emu_Log_%Y-%m-%d_%H-%M-%S.txt", localtime(&time_int));
  strftime(asc_name, MAX_LOG_NAME, "LIN-CP_emu_Log_%Y-%m-%d_%H-%M-%S.asc", localtime(&time_int));   //~~lazy~~
  strftime(uart_name, MAX_LOG_NAME, "LIN-CP_emu_Log_%Y-%m-%d_%H-%M-%S.log", localtime(&time_int));
  format_asc_date(time_string, MAX_TIME_STRING, localtime(&time_int));	//"Wed Nov 5 09:05:18.000 pm 2026"; we don't have easy access to sub-second so just use .000

#ifdef GENERATE_TEXT_LOG
  if ((log_file = fopen(log_name,"w")) == NULL){
    printf("Error opening Text Log file");
    exit(1);
  }
#endif

#ifdef GENERATE_ASC_LOG
  if ((asc_file = fopen(asc_name,"w")) == NULL){
    printf("Error opening .asc Log file");
    exit(1);
  }

  fprintf(asc_file, "date %s\n",time_string);
	fprintf(asc_file, "base hex  timestamps absolute\ninternal events logged\n// version 11.0.0\n");
	fprintf(asc_file, "Begin TriggerBlock %s\n",time_string);
	fprintf(asc_file, "%11.6f Start of measurement\n", ref_time);

	ref_time += 0.0028;
	fprintf(asc_file, "%11.6f Li SleepModeEvent 0 starting up in wake mode\n", ref_time);
#endif

#ifdef GENERATE_UART_LOG
  if ((uart_file = fopen(uart_name,"w")) == NULL){
    printf("Error opening UART Log file");
    exit(1);
  }
#endif

  signal(SIGINT, clean_up);   //free log file on ^c

  //printf("%d, %d\n", evToSe_miss, seToEv_miss);

  generic_frame_t *se_frames, *ev_frames;

  int se_frame_memory_location = shm_open(SE_FRAME_MEMORY_IDENTIFIER, O_RDWR, 0777);

  if (se_frame_memory_location < 0) {
      /* handle error */
      printf("se_shm_open failed!\n");
      exit(1);
  } else {

      se_frames = (generic_frame_t *)mmap(NULL, NUMBER_OF_FRAMES*sizeof(generic_frame_t), PROT_READ | PROT_WRITE, MAP_SHARED, se_frame_memory_location, 0);

      if (!se_frames || se_frames == MAP_FAILED)  {
          /* handle error */ ;
          printf("se mmap failed!\n");
          exit(1);
      }
  }
  schedule_picker_t *schedule_picker_p;

  int schedule_picker_memory_location = shm_open(SE_SCHEDULE_MEMORY_IDENTIFIER, O_RDWR, 0777);

  if (schedule_picker_memory_location < 0) {
      /* handle error */
      printf("shm_open failed!\n");
      exit(1);
  } else {

      schedule_picker_p = (schedule_picker_t *)mmap(NULL, sizeof(schedule_picker_t), PROT_READ | PROT_WRITE, MAP_SHARED, schedule_picker_memory_location, 0);

      if (!schedule_picker_p || schedule_picker_p == MAP_FAILED)  {
          /* handle error */ ;
          printf("mmap failed!\n");
          exit(1);
      }
  }

  int ev_frame_memory_location = shm_open(EV_FRAME_MEMORY_IDENTIFIER, O_RDWR, 0777);

  if (ev_frame_memory_location < 0) {
      /* handle error */
      printf("ev_shm_open failed!\n");
      exit(1);
  } else {

      ev_frames = (generic_frame_t *)mmap(NULL, NUMBER_OF_FRAMES*sizeof(generic_frame_t), PROT_READ | PROT_WRITE, MAP_SHARED, ev_frame_memory_location, 0);

      if (!ev_frames || ev_frames == MAP_FAILED)  {
          /* handle error */ ;
          printf("ev mmap failed!\n");
          exit(1);
      }
  }

  sem_t *se_lock = frame_lock_open(SE_FRAME_LOCK_IDENTIFIER);
  sem_t *ev_lock = frame_lock_open(EV_FRAME_LOCK_IDENTIFIER);
  if (se_lock == NULL || ev_lock == NULL)  {
      printf("frame lock sem_open failed (start ev and se first)!\n");
      exit(1);
  }

  schedule_action_t *current_schedule_p;
  const asc_slot_t *asc_slots = NULL;
  size_t asc_slot_count = 0;

  while(1)  {
#ifdef GENERATE_TEXT_LOG
    fprintf(log_file, "=========================================================\n");
    fprintf(log_file, "Schedule: %s, Transfer: %ld\n", schedule_strings[*schedule_picker_p], loop_number);
#endif
    switch(*schedule_picker_p)  {
      case LI0_LIN_NULL_SCHEDULE:
      case LI0_GOTO_SLEEP_SCHEDULE:
        goto loop_end;
      case LI0_Ver:
        current_schedule_p = schedule_ver;
        asc_slots = asc_slots_ver; asc_slot_count = sizeof(asc_slots_ver) / sizeof(asc_slots_ver[0]);
        break;
      case LI0_Init:
        current_schedule_p = schedule_init;
        asc_slots = asc_slots_init; asc_slot_count = sizeof(asc_slots_init) / sizeof(asc_slots_init[0]);
        break;
      case LI0_Op:
        current_schedule_p = schedule_op_base;
        asc_slots = asc_slots_op; asc_slot_count = sizeof(asc_slots_op) / sizeof(asc_slots_op[0]);
        break;
      case LI0_Op3:
        current_schedule_p = schedule_op_slash1;
        asc_slots = asc_slots_op3; asc_slot_count = sizeof(asc_slots_op3) / sizeof(asc_slots_op3[0]);
        break;
      case LI0_Op252:
        current_schedule_p = schedule_op_slash2;
        asc_slots = asc_slots_op252; asc_slot_count = sizeof(asc_slots_op252) / sizeof(asc_slots_op252[0]);
        break;
    }

    //copy the pass while both nodes are between passes; a node that holds its lock for 0.5 s is taken as gone
    if (!frame_lock_take(se_lock, 500))  {
      printf("SE not responding, pass skipped\n");
      goto loop_end;
    }
    if (!frame_lock_take(ev_lock, 500))  {
      frame_lock_give(se_lock);
      printf("EV not responding, pass skipped\n");
      goto loop_end;
    }

    generic_frame_t *copied_from[NUMBER_OF_FRAMES] = {NULL};   //for the .asc log: where each frame came from in this pass
    for(int i = 0; i< NUMBER_OF_FRAMES; i++)  {
      generic_frame_t *source, *destination;
      switch(current_schedule_p[i])  {
        case DoNothing:
          source = NULL;
          destination = NULL;
          break;
        case CopySeToEv:
          if(loop_number == seToEv_miss)  {
            source = NULL;
            destination = NULL;
          } else  {
            source = se_frames;
            destination = ev_frames;
          }
          break;
        case CopyEvToSe:
          if(loop_number == evToSe_miss)  {
            source = NULL;
            destination = NULL;
          } else  {
            source = ev_frames;
            destination = se_frames;
          }
          break;
      }
      if(source != NULL && destination != NULL) {
        for(int j = 0; j < 8; j++)  {
          destination[i].data[j] = source[i].data[j];
        }
        destination[i].flag = true;    //Set the received flag
        source[i].flag = true;         //Set the transmitted flag
#ifdef GENERATE_TEXT_LOG
        print_specific_frame(log_file, i, source[i].data);
#endif

        copied_from[i] = source;

#ifdef GENERATE_UART_LOG
        print_generic_frame_complete(uart_file, i, &(source[i]));
#endif
      }
    }
#ifdef GENERATE_ASC_LOG
    for (size_t k = 0; k < asc_slot_count; k++)  {   //one schedule cycle, in slot order (a frame in two slots appears twice)
      uint8_t f = asc_slots[k].frame;
      if (copied_from[f] != NULL)  {
        print_LIN_record(asc_file, ref_time + ASC_FRAME_TIME, f, &(copied_from[f][f]));
      }
      ref_time += asc_slots[k].delay_ms / 1000.0;
    }
#else
    (void)asc_slots; (void)asc_slot_count; (void)copied_from;
#endif
    frame_lock_give(ev_lock);
    frame_lock_give(se_lock);

loop_end:
    msleep(sleep_time);
    printf("Schedule: %s\n", schedule_strings[*schedule_picker_p]);
    loop_number++;
  }

  fclose(log_file);
  return 0;
}