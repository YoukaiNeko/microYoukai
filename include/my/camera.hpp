/* ===========================================================================
 * include/my/camera.hpp - 2D 正交机位
 *
 * 相机位置是可见区域中心；view 高度固定，宽度由显示区域宽高比推导。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_CAMERA_HPP
#define MICRO_YOUKAI_MY_CAMERA_HPP

#include "my/game_object.hpp"
#include "my/types.hpp"

#include <string>

namespace my {

class Camera : public GameObject {
public:
    explicit Camera(std::string name = "camera");

    Camera& setPosition(double x, double y);
    Camera& setRotation(double degrees);
    Camera& setViewHeight(double metres);
    double viewHeight() const { return viewHeight_; }
    void zoomBy(double factor);
    Camera& setClearColor(double r, double g, double b, double a);

    void viewMatrix(Mat2x3* out);
    void worldToView(double wx, double wy, double* vx, double* vy);
    void viewToWorld(double vx, double vy, double* wx, double* wy);
    double worldX();
    double worldY();
    double worldRotation();

    /* target 为观察指针；调用者必须保证目标比相机活得久。 */
    void follow(GameObject* target, double speed);
    void clearFollow();
    void setFollowOffset(double x, double y);
    void setDeadzone(double width, double height);
    void setBounds(double x0, double y0, double x1, double y1);
    void clearBounds();

    void update(double dt);

    double clearR() const { return clearR_; }
    double clearG() const { return clearG_; }
    double clearB() const { return clearB_; }
    double clearA() const { return clearA_; }

private:
    double viewHeight_;
    double clearR_, clearG_, clearB_, clearA_;
    GameObject* target_;
    double followSpeed_;
    double followOffsetX_, followOffsetY_;
    double deadzoneW_, deadzoneH_;
    bool boundsEnabled_;
    double boundsX0_, boundsY0_, boundsX1_, boundsY1_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_CAMERA_HPP */
