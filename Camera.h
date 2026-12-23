#ifndef CAMERA_H
#define CAMERA_H

#include "Angel.h"

// ---------------------------------------------------------------
//  Camera：只保存 eye / at / up 和投影参数，
//  view 与 projection 矩阵按实验 3.1 的推导手写（标准列主序）。
//  两种视角模式只是往 eye / at 里写不同的值，矩阵计算完全共用。
// ---------------------------------------------------------------
struct Camera
{
    glm::vec3 eye = glm::vec3(0.0f, 12.0f, 34.0f);
    glm::vec3 at = glm::vec3(0.0f, 2.0f, 0.0f);
    glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);

    float fov = 45.0f;
    float aspect = 1.0f;
    float nearZ = 0.1f;
    float farZ = 400.0f;

    // 观察矩阵：把世界坐标变换到相机坐标
    glm::mat4 getViewMatrix() const
    {
        glm::vec3 n = glm::normalize(eye - at);            // 相机朝向的反方向（z 轴）
        glm::vec3 u = glm::normalize(glm::cross(up, n));   // 右方向（x 轴）
        glm::vec3 v = glm::cross(n, u);                    // 上方向（y 轴）

        glm::mat4 m(1.0f);
        // 旋转部分：三个基向量按行摆放
        m[0][0] = u.x; m[1][0] = u.y; m[2][0] = u.z;
        m[0][1] = v.x; m[1][1] = v.y; m[2][1] = v.z;
        m[0][2] = n.x; m[1][2] = n.y; m[2][2] = n.z;
        // 平移部分：把相机位置移到原点
        m[3][0] = -glm::dot(u, eye);
        m[3][1] = -glm::dot(v, eye);
        m[3][2] = -glm::dot(n, eye);
        return m;
    }

    // 透视投影矩阵
    glm::mat4 getProjectionMatrix() const
    {
        float f = 1.0f / tanf(glm::radians(fov) * 0.5f);
        glm::mat4 m(1.0f);
        m[0][0] = f / aspect;
        m[1][1] = f;
        m[2][2] = (farZ + nearZ) / (nearZ - farZ);
        m[3][2] = (2.0f * farZ * nearZ) / (nearZ - farZ);
        m[2][3] = -1.0f;
        m[3][3] = 0.0f;
        return m;
    }
};

#endif
