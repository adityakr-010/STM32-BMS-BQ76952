#pragma once
// Nominal engineering inputs. Replace from traceable fixture measurements.
#define DESIGN 4900
#define CC_GAIN 3.7842f
#define CURRENT_OFFSET_MA 0
#define BLEED_MA 60.f
#define MAX_DSG_MA 5000
#define MAX_CHG_MA 1000
#define MAX_GAP_MS 350u
#define REST_MS 600000u
#define LEARN_SPAN .4f              // smallest SOC swing between rests used for capacity
#define LEARN_MAX_MS 86400000u      // current offset builds up, so a reference expires
