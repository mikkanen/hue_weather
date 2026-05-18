#include <iostream>
#include <fstream>
#include <string>
#include <memory>
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <hueplusplus/Bridge.h>
#include <hueplusplus/Light.h>
#include <hueplusplus/LinHttpHandler.h>

using json = nlohmann::json;
using namespace hueplusplus;

// --- JSON-konfiguraation lukeminen ---
struct Config {
    std::string bridge_ip;
    std::string username;
    std::string location;
    int light_id;
    std::string owm_api_key;
};

Config loadConfig(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open())
        throw std::runtime_error("Failed to open config file");

    json j;
    file >> j;
    return Config{j["bridge_ip"], j["username"], j["location"], j["light_id"], j["owm_api_key"]};
}

// --- CURL HTTP GET ---
size_t WriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    ((std::string*)userp)->append((char*)contents, size * nmemb);
    return size * nmemb;
}

std::string httpGet(const std::string& url) {
    CURL* curl = curl_easy_init();
    std::string readBuffer;
    if(curl) {
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &readBuffer);
        CURLcode res = curl_easy_perform(curl);
        if(res != CURLE_OK)
            std::cerr << "curl error: " << curl_easy_strerror(res) << std::endl;
        curl_easy_cleanup(curl);
    }
    return readBuffer;
}

// --- Hae sää ---
std::string getWeather(const Config& cfg) {
    std::string url = "http://api.openweathermap.org/data/2.5/weather?q=" + cfg.location +
                      "&appid=" + cfg.owm_api_key;

    std::cout << "Fetching weather from: " << url << std::endl;

    std::string response = httpGet(url);

    std::cout << "Weather API response: " << response << std::endl;
    
    if(response.empty()) return "Unknown";

    json j = json::parse(response);
    if(j.contains("weather") && j["weather"].is_array() && !j["weather"].empty())
        return j["weather"][0]["main"].get<std::string>();

    return "Unknown";
}

// --- Päivitä valo sään mukaan ---
void setLightByWeather(Bridge& bridge, int lightId, const std::string& weather)
{
    // Hae valo kopiona
    Light light = bridge.lights().get(lightId);

    int hue = 0;
    int sat = 200;
    int bri = 200;

    if(weather == "Rain"){
        hue = 46920;
        sat = 220;
    } else if(weather == "Clouds"){
        hue = 25500;
        sat = 120;
    } else if(weather == "Clear"){
        hue = 10000;
        sat = 80;
    } else if (weather == "Drizzle"){
        hue = 46920;
        sat = 220;
    } else if (weather == "Thunderstorm"){
        hue = 56100;
        sat = 254;
        bri = 180;
    } else if (weather == "Snow"){
        hue = 34125;
        sat = 60;
        bri = 220;
    } else if (weather == "Mist" || weather == "Fog") {
        hue = 25500;
        sat = 100;
        bri = 200;
    }
    else { // Unknown or other weather
        hue = 12750; // Neutral color
        sat = 100;
        bri = 150;
    }
    light.transaction().setBrightness(bri).setColorHue(hue).
        setColorSaturation(sat).setOn(true).commit();
        
    // Aseta parametrit Light-oliolle
    // light.on(true);
    // light.setBrightness(bri);
    // light.setColorSaturation(sat);
    // light.setColorHue(hue);

    // Päivitä valo sillalle (jos library vaatii update-metodia)
    // light.update();
}

int main() {
    try {
        Config cfg = loadConfig("config.json");

        // Luo HTTP-handler (esim. LinHttpHandler)
        auto handler = std::make_shared<LinHttpHandler>();

        // Luo Bridge
        int port = 80;
        Bridge bridge(cfg.bridge_ip, port, cfg.username, handler);

        // Hae sää
        std::string weather = getWeather(cfg);
        std::cout << "Current weather: " << weather << std::endl;

        // Päivitä valo
        setLightByWeather(bridge, cfg.light_id, weather);
        std::cout << "Light updated according to weather!" << std::endl;

    } catch(const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}
