#include <opencv2/opencv.hpp>
#include <opencv2/aruco.hpp>
#include "httplib.h"
#include <thread>
#include <mutex>
#include <iostream>
#include <chrono>

#define IPHOTSPOTHEAVEN "http://10.89.37.122:8080/video"
#define IPHOTSPOTNAREN "http://10.173.62.152:8080/video"
#define IPWIFIKOST "http://192.168.0.100:8080/video"

std::string cameraIP = IPWIFIKOST;
std::mutex ipMutex;
bool isScreenshotRequested = false;

void serverThread() {
    httplib::Server svr;

    svr.Get("/screenshot", [](const httplib::Request &, httplib::Response &res) {
        isScreenshotRequested = true;
        res.set_content("Screenshot requested!", "text/plain");
    });

    svr.Post("/setip", [](const httplib::Request &req, httplib::Response &res){
        if(req.has_param("ip")){
            std::lock_guard<std::mutex> lock(ipMutex);
            cameraIP = req.get_param_value("ip");
            res.set_content("IP updated!", "text/plain");
        } else {
            res.set_content("Need ip param", "text/plain");
        }
    });

    std::cout << "[SERVER] Running on port 5000..." << std::endl;
    svr.listen("0.0.0.0", 5000);
}

int main() {
    std::thread t(serverThread);
    t.detach();

    cv::namedWindow("Deteksi ArUco", cv::WINDOW_NORMAL);
    cv::setWindowProperty("Deteksi ArUco", cv::WND_PROP_FULLSCREEN, cv::WINDOW_FULLSCREEN);


    cv::Ptr<cv::aruco::Dictionary> dictionary =
        cv::aruco::getPredefinedDictionary(cv::aruco::DICT_5X5_1000);

    cv::VideoCapture cam;

    while (true) {
        {
            std::lock_guard<std::mutex> lock(ipMutex);
            cam.open(cameraIP);
        }

        if (!cam.isOpened()) {
            std::cerr << "Gagal membuka IP Camera!" << std::endl;
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            continue;
        }

        cv::Mat frame;
        cam >> frame;
        if (frame.empty()) continue;

        // Deteksi Aruco
        std::vector<int> ids;
        std::vector<std::vector<cv::Point2f>> corners;
        cv::aruco::detectMarkers(frame, dictionary, corners, ids);

        if (!ids.empty()) {
            for (int i = 0; i < ids.size(); i++) {
                for (int j = 0; j < 4; j++) {
                    cv::line(frame,
                             corners[i][j],
                             corners[i][(j+1)%4],
                             cv::Scalar(0,255,255), 3);
                }

                cv::Point2f pos = corners[i][0] - cv::Point2f(0, 10);

                cv::putText(frame,
                            "ID: " + std::to_string(ids[i]),
                            pos,
                            cv::FONT_HERSHEY_SIMPLEX,
                            0.8,
                            cv::Scalar(0,255,255),
                            2);
            }
        }

        cv::imshow("Deteksi ArUco", frame);

        // Screenshot jika diminta lewat server
        if (isScreenshotRequested) {
            auto now = std::chrono::system_clock::now();
            auto t = std::chrono::system_clock::to_time_t(now);
            std::string filename = "capture_" + std::to_string(t) + ".jpg";

            cv::imwrite(filename, frame);
            std::cout << "Screenshot saved: " << filename << std::endl;
            isScreenshotRequested = false;
        }

        if (cv::waitKey(1) == 27) break; // ESC exit
    }

    cam.release();
    cv::destroyAllWindows();
    return 0;
}
