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
#include <signal.h>
#include "lin-cp.h"
#include <errno.h>
#include "info_code_handler.h"
#include "protocol_version_handler.h"
#include "scheduler.h"

generic_frame_t *all_frames;
static sem_t *frame_lock;
schedule_picker_t *schedule_picker_p;

CREATE_FRAME_POINTERS();

void clean_up(int sig)
{
  (void)sig;
  shm_unlink(FRAME_MEMORY_IDENTIFIER);
  sem_unlink(FRAME_LOCK_IDENTIFIER);
#ifdef SE_CONFIG
  shm_unlink(SE_SCHEDULE_MEMORY_IDENTIFIER);
#endif
  exit(0);
}

void sig_user_1(int sig) {   //for asynchronous tests
  (void)sig;
  printf("SIGUSR1 Received!\n");
  //print_all_info_codes(A);
  //printf("code %X status is %x\n", 0x25, check_remote_code(0x25));
  printf("pver %X status is %x\n", 0x0, check_rcvd_pvers(0,0x0));
  printf("pver %X status is %x\n", 252, check_rcvd_pvers(0,252));
  printf("pver %X status is %x\n", 75, check_rcvd_pvers(0,75));
}

uint32_t ScheduleTest(void *ptr) {
  PrintCmdsString("Scheduled!!\r\n",0);
  return 2000;
}

int main()  {
  int frame_memory_location = shm_open(FRAME_MEMORY_IDENTIFIER, O_RDWR | O_CREAT, 0777);

  if (frame_memory_location < 0) {
      /* handle error */
      printf("shm_open failed!\n");
      exit(1);
  } else {

      ftruncate(frame_memory_location, NUMBER_OF_FRAMES*sizeof(generic_frame_t));
      all_frames = (generic_frame_t *)mmap(NULL, NUMBER_OF_FRAMES*sizeof(generic_frame_t), PROT_READ | PROT_WRITE, MAP_SHARED, frame_memory_location, 0);

      if (!all_frames || all_frames == MAP_FAILED)  {
          /* handle error */ ;
          printf("mmap failed!\n");
          exit(1);
      }
  }

#ifdef SE_CONFIG
  int schedule_picker_memory_location = shm_open(SE_SCHEDULE_MEMORY_IDENTIFIER, O_RDWR | O_CREAT, 0777);

  if (schedule_picker_memory_location < 0) {
      /* handle error */
      printf("shm_open failed!\n");
      exit(1);
  } else {

      ftruncate(schedule_picker_memory_location, sizeof(schedule_picker_t));
      schedule_picker_p = (schedule_picker_t *)mmap(NULL, sizeof(schedule_picker_t), PROT_READ | PROT_WRITE, MAP_SHARED, schedule_picker_memory_location, 0);

      if (!schedule_picker_p || schedule_picker_p == MAP_FAILED)  {
          /* handle error */ ;
          printf("mmap failed!\n");
          exit(1);
      }
  }
#endif

  frame_lock = frame_lock_create(FRAME_LOCK_IDENTIFIER);
  if (frame_lock == NULL)  {
      printf("sem_open failed!\n");
      exit(1);
  }

  signal(SIGINT, clean_up);     //free memory on ^c
  signal(SIGUSR1, sig_user_1);  //asynchronous tests

  init_delay_table();

  ASSIGN_ALL_FRAMES();

  init_all_frames(all_frames);
#ifdef EV_CONFIG
  l_bool_wr_LI0_EvResponseError(0);   // a LIN driver owns this bit; there is none here and no response ever fails, so keep it at its start value
#endif

  InitializeLINCP();
  DetermineLINCPState(A, startLIN);

  //print_all_frames(all_frames);
  //verify_type_sizes();
  //init_all_frames(all_frames);
  //print_all_frames(all_frames);
  //SeVersionList_p->SeSelectedVersion = 2;
  //SeVersionList_p->SeVersionPageNumber = 0;
  //SeVersionList_p->SeStatusVer = 0;
  //print_all_frames(all_frames);
  //schedule_if_unscheduled(2000, ScheduleTest, NULL);

  while(1)  {
    (void)frame_lock_take(frame_lock, -1);   //the bus holds it only while it copies a schedule pass
    DetermineLINCPState(A, continueOnLIN);
    //print_all_frames(all_frames);
    //printf("=============================================\n");
    process_delay_table();
    frame_lock_give(frame_lock);
    msleep(CYCLE_TIME);
  }

  shm_unlink(FRAME_MEMORY_IDENTIFIER);
#ifdef SE_CONFIG
  shm_unlink(SE_SCHEDULE_MEMORY_IDENTIFIER);
#endif

  return 0;
}