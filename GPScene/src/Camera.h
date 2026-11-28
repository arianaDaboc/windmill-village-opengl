#pragma once
#include "Common.h"

class Camera {
public:
    glm::vec3 position{ 14.0f, 5.0f, 52.0f };
    float yaw = -104.0f;
    float pitch = -6.0f;
    float fov = 60.0f;
    float speed = 8.0f;
    float sensitivity = 0.12f;

    glm::vec3 front() const {
        float cy = std::cos(glm::radians(yaw)), sy = std::sin(glm::radians(yaw));
        float cp = std::cos(glm::radians(pitch)), sp = std::sin(glm::radians(pitch));
        return glm::normalize(glm::vec3(cy * cp, sp, sy * cp));
    }
    glm::vec3 right() const { return glm::normalize(glm::cross(front(), glm::vec3(0, 1, 0))); }
    glm::vec3 up() const { return glm::normalize(glm::cross(right(), front())); }

    glm::mat4 view() const { return glm::lookAt(position, position + front(), glm::vec3(0, 1, 0)); }
    glm::mat4 projection(float aspect) const { return glm::perspective(glm::radians(fov), aspect, 0.1f, 600.0f); }

    void rotate(float dx, float dy) {
        yaw += dx * sensitivity;
        pitch = glm::clamp(pitch - dy * sensitivity, -89.0f, 89.0f);
    }
    void zoom(float amount) { fov = glm::clamp(fov - amount * 2.0f, 15.0f, 90.0f); }

    void lookAt(const glm::vec3& target) {
        glm::vec3 d = glm::normalize(target - position);
        pitch = glm::degrees(std::asin(glm::clamp(d.y, -1.0f, 1.0f)));
        yaw = glm::degrees(std::atan2(d.z, d.x));
    }
};
