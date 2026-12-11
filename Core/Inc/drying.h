#pragma once
#define DRYING_H

void dryingInit(void);
void dryingStoreSample(float time_hours, float weight);
void dryingUpdatePrediction(void);
float dryingGetETA(float weight);
float dryingGetProgress(float weight);
float dryingGetK(void);
