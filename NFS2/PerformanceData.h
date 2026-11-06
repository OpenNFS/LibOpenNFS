#pragma once
#include <Entities/Car.h>
#include <algorithm>
#include <array>
#include <bit>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <Shared/FSH/Qfs3Compression.h>
#include <Shared/FSH/QfsCompression.h>

namespace LibOpenNFS::NFS2 {
    // PC p<car>.DAT and PS1 zp<car>.DAT/QDA. Field order/types are recorded
    // in the shipped P*.DES descriptions. Fixed fields are signed 16.16.
    // NFS3 PS1 appends three values to the same 356-byte performance record.
    inline std::optional<Car::PhysicsData> ReadPerformanceData(std::span<uint8_t const> bytes) {
        constexpr size_t recordSize = 356;
        if (bytes.size() != recordSize && bytes.size() != recordSize + 12) return std::nullopt;
        auto integer = [&](size_t offset) {
            uint32_t value = uint32_t(bytes[offset]) | uint32_t(bytes[offset+1]) << 8 |
                             uint32_t(bytes[offset+2]) << 16 | uint32_t(bytes[offset+3]) << 24;
            return std::bit_cast<int32_t>(value);
        };
        auto fixed = [&](size_t offset) { return integer(offset) / 65536.f; };
        Car::PhysicsData result;
        result.mass = fixed(0);
        int const gears = integer(4), shiftDelay = integer(8), redline = integer(240);
        result.maximumVelocityOfCar = fixed(244);
        if (result.mass < 100 || result.mass > 20000 || gears < 3 || gears > 8 || shiftDelay < 0 || shiftDelay > 255 ||
            redline < 1000 || redline > 20000 || result.maximumVelocityOfCar <= 0 || result.maximumVelocityOfCar > 300)
            return std::nullopt;
        result.numberOfGearsManual = result.numberOfGearsAutomatic = static_cast<uint8_t>(gears);
        result.gearShiftDelay = static_cast<uint8_t>(shiftDelay);
        for (size_t i = 0; i < 8; ++i) {
            result.velocityToRpmRatioManual.push_back(fixed(12 + i * 4));
            result.gearEfficiencyManual.push_back(fixed(44 + i * 4));
        }
        result.velocityToRpmRatioAutomatic = result.velocityToRpmRatioManual;
        result.gearEfficiencyAutomatic = result.gearEfficiencyManual;
        for (size_t i = 0; i < 41; ++i) result.torqueCurve.push_back(fixed(76 + i * 4));
        result.torqueCurveRpmStep = 256.f;
        result.engineRedlineInRpm = static_cast<uint32_t>(redline);
        result.topSpeedCap = result.maximumVelocityOfCar;
        result.frontDriveRatio = fixed(248);
        result.maximumBrakingDeceleration = fixed(252);
        result.frontBiasBrakeRatio = fixed(256);
        result.wheelBase = fixed(292);
        result.frontGripBias = fixed(296);
        result.minimumSteeringAcceleration = fixed(300);
        result.turnInRamp = static_cast<float>(integer(304));
        result.turnOutRamp = static_cast<float>(integer(308));
        result.lateralAccelerationGripMultiplier = fixed(312);
        result.aerodynamicDownforceMultiplier = fixed(316);
        result.gasOffFactor = fixed(320);
        result.gTransferFactor = fixed(324);
        result.slideMultiplier = fixed(328);
        result.spinVelocityCap = fixed(332);
        result.slideVelocityCap = fixed(336);
        result.slideAssistanceFactor = static_cast<float>(integer(340));
        if (result.frontDriveRatio < 0 || result.frontDriveRatio > 1 || result.frontBiasBrakeRatio < 0 ||
            result.frontBiasBrakeRatio > 1 || result.maximumBrakingDeceleration <= 0 ||
            result.maximumBrakingDeceleration > 100 || result.lateralAccelerationGripMultiplier <= 0 ||
            result.lateralAccelerationGripMultiplier > 20 || result.wheelBase <= 0 || result.wheelBase > 20 ||
            std::any_of(result.torqueCurve.begin(), result.torqueCurve.end(), [](float torque) { return torque < 0 || torque > 10000; }))
            return std::nullopt;
        // Existing Bullet controls use km/h and apply engine force to
        // each rear wheel. Keep their units distinct from the original m/s.
        result.maxSpeed = result.maximumVelocityOfCar * 3.6f;
        constexpr float radiansPerRpm = 0.104719755f;
        float const peakTorque = *std::max_element(result.torqueCurve.begin(), result.torqueCurve.end());
        result.maxEngineForce = peakTorque * result.velocityToRpmRatioManual[2] *
                                result.gearEfficiencyManual[2] * radiansPerRpm * .5f;
        // The original grip multiplier is not Bullet's tyre friction value.
        // Retain the engine's calibrated raycast-vehicle friction baseline.
        // Bullet needs a physical road-wheel limit. The legacy 0.15-radian
        // default gives these cars a turning circle too wide for tight bends.
        // This is an adapter setting, not an original simulation coefficient.
        constexpr float maximumBulletSteeringAngle = .5f;
        result.steeringClamp = maximumBulletSteeringAngle;
        if (result.maxEngineForce <= 0 || result.maxEngineForce > 100000) return std::nullopt;
        return result;
    }

    inline std::optional<Car::PhysicsData> LoadPerformanceData(std::filesystem::path const &path) {
        std::ifstream input(path, std::ios::binary | std::ios::ate);
        if (!input || input.tellg() <= 0 || input.tellg() > 4096) return std::nullopt;
        std::vector<uint8_t> bytes(static_cast<size_t>(input.tellg()));
        input.seekg(0);
        if (!input.read(reinterpret_cast<char *>(bytes.data()), bytes.size())) return std::nullopt;
        try {
            if (bytes.size() >= 2 && bytes[1] == 0xfb && (bytes[0] & 0xf8) == 0x30)
                bytes = Shared::DecompressQfs3(bytes, 368);
            else if (Shared::QfsCompression::IsCompressed(bytes)) {
                auto const size = Shared::QfsCompression::GetUncompressedSize(bytes.data());
                if (size != 356 && size != 368) return std::nullopt;
                bytes = Shared::QfsCompression::Decompress(bytes);
            }
            return ReadPerformanceData(bytes);
        } catch (std::runtime_error const &) {
            return std::nullopt;
        }
    }
}
