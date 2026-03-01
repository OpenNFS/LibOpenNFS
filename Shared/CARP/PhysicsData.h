#pragma once

#include "CarpFile.h"
#include "../../Entities/Car.h"

// Preserve all CARP values for both PC loaders. Legacy Bullet tuning remains
// separate from the original handling parameters.
namespace LibOpenNFS::Shared {
    inline Car::PhysicsData ToPhysicsData(CarpFile const &carpFile) {
        Car::PhysicsData physicsData;

        // Old fields (for backwards compatibility with Bullet physics)
        physicsData.mass = carpFile.mass;
        physicsData.maxSpeed = carpFile.topSpeedCap * 3.6f; // topSpeedCap is in m/s
        physicsData.suspensionStiffness = carpFile.suspensionStiffness * 750.f;
        physicsData.originalSuspensionStiffness = carpFile.suspensionStiffness;
        physicsData.maxBreakingForce = carpFile.maximumBrakingDeceleration * 3.6f;

        // NFS3/NFS4 carp.txt fields
        physicsData.serialNumber = carpFile.serialNumber;
        physicsData.carClassification = carpFile.carClassification;
        physicsData.numberOfGearsManual = carpFile.numberOfGearsManual;
        physicsData.numberOfGearsAutomatic = carpFile.numberOfGearsAutomatic;
        physicsData.gearShiftDelay = carpFile.gearShiftDelay;
        physicsData.shiftBlipInRpm = carpFile.shiftBlipInRpm;
        physicsData.brakeBlipInRpm = carpFile.brakeBlipInRpm;
        physicsData.velocityToRpmRatioManual = carpFile.velocityToRpmRatioManual;
        physicsData.velocityToRpmRatioAutomatic = carpFile.velocityToRpmRatioAutomatic;
        physicsData.gearRatiosManual = carpFile.gearRatiosManual;
        physicsData.gearRatiosAutomatic = carpFile.gearRatiosAutomatic;
        physicsData.gearEfficiencyManual = carpFile.gearEfficiencyManual;
        physicsData.gearEfficiencyAutomatic = carpFile.gearEfficiencyAutomatic;
        physicsData.torqueCurve = carpFile.torqueCurve;
        physicsData.finalGearManual = carpFile.finalGearManual;
        physicsData.finalGearAutomatic = carpFile.finalGearAutomatic;
        physicsData.engineMinimumRpm = carpFile.engineMinimumRpm;
        physicsData.engineRedlineInRpm = carpFile.engineRedlineInRpm;
        physicsData.maximumVelocityOfCar = carpFile.maximumVelocityOfCar;
        physicsData.topSpeedCap = carpFile.topSpeedCap;
        physicsData.frontDriveRatio = carpFile.frontDriveRatio;
        physicsData.usesAntilockBrakeSystem = carpFile.usesAntilockBrakeSystem;
        physicsData.maximumBrakingDeceleration = carpFile.maximumBrakingDeceleration;
        physicsData.frontBiasBrakeRatio = carpFile.frontBiasBrakeRatio;
        physicsData.gasIncreasingCurve = carpFile.gasIncreasingCurve;
        physicsData.gasDecreasingCurve = carpFile.gasDecreasingCurve;
        physicsData.brakeIncreasingCurve = carpFile.brakeIncreasingCurve;
        physicsData.brakeDecreasingCurve = carpFile.brakeDecreasingCurve;
        physicsData.wheelBase = carpFile.wheelBase;
        physicsData.frontGripBias = carpFile.frontGripBias;
        physicsData.powerSteering = carpFile.powerSteering;
        physicsData.minimumSteeringAcceleration = carpFile.minimumSteeringAcceleration;
        physicsData.turnInRamp = carpFile.turnInRamp;
        physicsData.turnOutRamp = carpFile.turnOutRamp;
        physicsData.lateralAccelerationGripMultiplier = carpFile.lateralAccelerationGripMultiplier;
        physicsData.aerodynamicDownforceMultiplier = carpFile.aerodynamicDownforceMultiplier;
        physicsData.gasOffFactor = carpFile.gasOffFactor;
        physicsData.gTransferFactor = carpFile.gTransferFactor;
        physicsData.turningCircleRadius = carpFile.turningCircleRadius;
        physicsData.tireSpecsFront = carpFile.tireSpecsFront;
        physicsData.tireSpecsRear = carpFile.tireSpecsRear;
        physicsData.tireWear = carpFile.tireWear;
        physicsData.slideMultiplier = carpFile.slideMultiplier;
        physicsData.spinVelocityCap = carpFile.spinVelocityCap;
        physicsData.slideVelocityCap = carpFile.slideVelocityCap;
        physicsData.slideAssistanceFactor = carpFile.slideAssistanceFactor;
        physicsData.pushFactor = carpFile.pushFactor;
        physicsData.lowTurnFactor = carpFile.lowTurnFactor;
        physicsData.highTurnFactor = carpFile.highTurnFactor;
        physicsData.pitchRollFactor = carpFile.pitchRollFactor;
        physicsData.roadBumpinessFactor = carpFile.roadBumpinessFactor;
        physicsData.spoilerFunctionType = carpFile.spoilerFunctionType;
        physicsData.spoilerActivationSpeed = carpFile.spoilerActivationSpeed;
        physicsData.gradualTurnCutoff = carpFile.gradualTurnCutoff;
        physicsData.mediumTurnCutoff = carpFile.mediumTurnCutoff;
        physicsData.sharpTurnCutoff = carpFile.sharpTurnCutoff;
        physicsData.mediumTurnSpeedModifier = carpFile.mediumTurnSpeedModifier;
        physicsData.sharpTurnSpeedModifier = carpFile.sharpTurnSpeedModifier;
        physicsData.extremeTurnSpeedModifier = carpFile.extremeTurnSpeedModifier;
        physicsData.subdivideLevel = carpFile.subdivideLevel;
        physicsData.cameraArm = carpFile.cameraArm;
        physicsData.bodyDamage = carpFile.bodyDamage;
        physicsData.engineDamage = carpFile.engineDamage;
        physicsData.suspensionDamage = carpFile.suspensionDamage;
        physicsData.engineTuning = carpFile.engineTuning;
        physicsData.breakBalance = carpFile.breakBalance;
        physicsData.steeringSpeed = carpFile.steeringSpeed;
        physicsData.gearRatFactor = carpFile.gearRatFactor;
        physicsData.aeroFactor = carpFile.aeroFactor;
        physicsData.tireFactor = carpFile.tireFactor;
        physicsData.aiAcc0AccelerationTable = carpFile.aiAcc0AccelerationTable;
        physicsData.aiAcc1AccelerationTable = carpFile.aiAcc1AccelerationTable;
        physicsData.aiAcc2AccelerationTable = carpFile.aiAcc2AccelerationTable;
        physicsData.aiAcc3AccelerationTable = carpFile.aiAcc3AccelerationTable;
        physicsData.aiAcc4AccelerationTable = carpFile.aiAcc4AccelerationTable;
        physicsData.aiAcc5AccelerationTable = carpFile.aiAcc5AccelerationTable;
        physicsData.aiAcc6AccelerationTable = carpFile.aiAcc6AccelerationTable;
        physicsData.aiAcc7AccelerationTable = carpFile.aiAcc7AccelerationTable;
        // NFS4 specific
        physicsData.understeerGradient = carpFile.understeerGradient;

        return physicsData;
    }
}
