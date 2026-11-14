# NB3-only third-party code for the IMU: Bosch's BMI270 SensorAPI (BSD-3),
# fetched at its tag by fetch_repos.py. bmi270.c carries the configuration
# the chip needs on every power-up; bmi2.c is the register layer around it.
set(BMI270_DIR "${CMAKE_CURRENT_LIST_DIR}/../../bmi270-sensorapi")
if(NOT EXISTS "${BMI270_DIR}/bmi270.c")
    message(FATAL_ERROR "bmi270-sensorapi not found: run 'python fetch_repos.py' first")
endif()

idf_component_register(SRCS "${BMI270_DIR}/bmi2.c" "${BMI270_DIR}/bmi270.c"
                       INCLUDE_DIRS "${BMI270_DIR}")

# Third-party code keeps its own warnings out of NB3's -Werror.
target_compile_options(${COMPONENT_LIB} PRIVATE -w)
