#pragma once
#include <cstdint>
unsigned runV8MathChecks();
float v8CycleFuel(float air,float rpm,float map,float lambda);
float v8Dwell(float rpm,float battery);

float v8Advance(float rpm,float map,unsigned cylinder);

float v8CorrectedAdvance(float rpm,float map,unsigned cylinder,float clt,float iat);
