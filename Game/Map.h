#pragma once
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace alpine {
// A circuit with the land around it. Tools write what belongs to one of them into a folder of its own in Build, everything else is shared and
// lies in Serein. One of them is chosen before anything is loaded. To change it the program starts again.
struct Map {
    enum Place { Serein, Momiji, Places };
    // Word on the command line, folder, names on the screen.
    const char *word,*folder,*name,*shout,*head,*region,*length,*corners,*records;
    // Metres that the road is narrower on each side than the 12 m of the first circuit.
    float slim;
    static const Map &at(int k) {
        static constexpr Map all[Places]={
            {"serein","Serein","Lac Serein","LAC SEREIN","ALPINE GRAND PRIX","SWISS ALPS","9.57 KM","16 CORNERS","records.bin",0},
            {"momiji","Momiji","Momiji Pass","MOMIJI PASS","AUTUMN MOUNTAIN ROAD","JAPAN","6.77 KM","25 CORNERS","records-momiji.bin",1}};
        return all[k];
    }
    static inline int chosen=Serein;
    static const Map &now() {return at(chosen);}
    // The lake with its villages, railway, lift and boats.
    static bool alps() {return chosen==Serein;}
    static float narrow() {return now().slim;}
    // Where the street of the maple pass has its stone pavement, in metres along the road.
    static constexpr float street[2]={52,628};
    // The picture that fills the screen for a circuit. Places stands for the cover, which shows all of them.
    static std::string picture(int k) {return k==Places?"Serein/Cover.jpg":std::string(at(k).folder)+"/Poster.jpg";}
    // A file of this circuit.
    static std::string own(const std::string &name) {return std::string(now().folder)+"/"+name;}
    // A file of this circuit, or the one that all share.
    static std::string any(const std::string &name,const char *shared="Serein") {
        const auto mine=own(name);
        return std::filesystem::exists(mine)?mine:std::string(shared)+"/"+name;
    }
    // Words on the command line come first, then what the settings say. Tests without a word use the first circuit.
    template<class Ask> static void start(bool alone,const char *settings,Ask asked) {
        int want=Serein;
        if(!alone) {
            std::ifstream in(settings);
            std::string key;
            for(int v;in>>key>>v;) if(key=="CIRCUIT" && v>=0 && v<Places) want=v;
        }
        for(int k=0;k<Places;k++) if(asked(at(k).word)) want=k;
        // Somebody may have deleted the folder, or built only the first circuit.
        chosen=std::filesystem::exists(std::string(at(want).folder)+"/Land.tri")?want:Serein;
    }
    static bool built(int k) {return std::filesystem::exists(std::string(at(k).folder)+"/Land.tri");}
};
}
