#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <vector>

#include "../include/parse_config.hpp"

using namespace std;

// Helpers used only by SimConfig::load
namespace
{

string trim(const string& s_)
{
    size_t first = s_.find_first_not_of(" \t\r");
    if (first == string::npos)
        return "";
    size_t last = s_.find_last_not_of(" \t\r");
    return s_.substr(first, last - first + 1);
}

// Text -> value conversions; each returns false if the whole text is not a valid value
bool parse(const string& text_, string& out_) { out_ = text_; return true; }
bool parse(const string& text_, bool& out_)
{
    if (text_ == "true") { out_ = true; return true; }
    if (text_ == "false") { out_ = false; return true; }
    return false;
}
bool parse(const string& text_, double& out_)
{
    try { size_t n; out_ = stod(text_, &n); return n == text_.size(); } catch (...) { return false; }
}
bool parse(const string& text_, int& out_)
{
    try { size_t n; out_ = stoi(text_, &n); return n == text_.size(); } catch (...) { return false; }
}
bool parse(const string& text_, size_t& out_)
{
    if (text_.empty() || text_[0] == '-') return false;
    try { size_t n; out_ = stoul(text_, &n); return n == text_.size(); } catch (...) { return false; }
}

/**
 * @brief Reads a "key = value" config file once and hands out typed values
 *
 * Errors (missing or unparsable keys) are collected instead of exiting on the first one,
 * so finish() can report every problem in the file at once.
 */
class ConfigFile
{
    public:
        explicit ConfigFile(const string& path_) : path(path_)
        {
            ifstream file(path_);
            if (!file.is_open())
            {
                cout << "ERROR: Unable to open config file " << path_ << endl;
                exit(1);
            }
            string line;
            while (getline(file, line))
            {
                size_t pos = line.find('=');
                if (pos == string::npos)
                    continue;
                string key = trim(line.substr(0, pos));
                if (!key.empty())
                    this->values[key] = trim(line.substr(pos + 1));
            }
        }

        /// @brief Value of a key that must be present
        template <typename T> T required(const string& key_)
        {
            T value{};
            this->used.insert(key_);
            auto it = this->values.find(key_);
            if (it == this->values.end())
                this->errors.push_back(key_ + " is missing");
            else if (!parse(it->second, value))
                this->errors.push_back(key_ + " = \"" + it->second + "\" could not be parsed");
            return value;
        }

        /// @brief Value of a key, or default_ if the key is absent
        template <typename T> T optional(const string& key_, T default_)
        {
            this->used.insert(key_);
            if (this->values.find(key_) == this->values.end())
                return default_;
            return this->required<T>(key_);
        }

        /// @brief Value of a key that must be one of choices_
        string required_choice(const string& key_, const vector<string>& choices_)
        {
            string value = this->required<string>(key_);
            for (const string& choice : choices_)
                if (value == choice)
                    return value;
            if (this->values.count(key_))
                this->errors.push_back(key_ + " = \"" + value + "\" is not one of the allowed values");
            return value;
        }

        /// @brief Records a problem that involves more than one key
        void error(const string& message_)
        {
            this->errors.push_back(message_);
        }

        /// @brief Keys that may appear in a file but are not used by the simulator
        void ignore(const vector<string>& keys_)
        {
            for (const string& key : keys_)
                this->used.insert(key);
        }

        /// @brief Warns about unrecognized keys; prints every error and exits if there were any
        void finish()
        {
            for (const auto& kv : this->values)
                if (!this->used.count(kv.first))
                    cout << "WARNING: " << this->path << ": unrecognized key \"" << kv.first << "\" (typo?)" << endl;
            if (!this->errors.empty())
            {
                cout << "ERROR: " << this->path << " has " << this->errors.size() << " problem(s):" << endl;
                for (const string& e : this->errors)
                    cout << "  - " << e << endl;
                exit(1);
            }
        }

    private:
        string path;
        map<string, string> values;
        set<string> used;
        vector<string> errors;
};

} // namespace

SimConfig SimConfig::load(const string& path_)
{
    ConfigFile f(path_);
    SimConfig c;

    // Array
    c.memory_type = f.required_choice("memory_type", {"ReRAM", "MTJ", "PCM"});
    c.num_rows    = f.required<size_t>("num_row");
    c.num_cols    = f.required<size_t>("num_col");
    c.num_imm     = f.optional<size_t>("num_imm", 0);
    c.num_pipelines = f.optional<int>("num_pipelines", 1);
    c.num_cycles  = f.optional<int>("num_cycles", -1);
    c.logic_family = f.optional<string>("logic_family", "");
    c.num_tiles    = f.optional<int>("num_tiles", 1);
    c.R_wire      = f.required<double>("ohm_R_wire");
    c.C_wire      = f.required<double>("farad_C_wire");
    c.R_off       = f.required<double>("ohm_selector_off");
    c.R_HRS       = f.required<double>("ohm_R_HRS");
    c.R_LRS       = f.required<double>("ohm_R_LRS");

    // Voltages
    c.V_SET       = f.required<double>("volt_SET");
    c.V_RESET     = f.required<double>("volt_RESET");
    c.V_READ      = f.required<double>("volt_READ");
    c.V_GND       = f.optional<double>("volt_GND", 0.0);
    c.V_MAGIC     = f.required<double>("volt_MAGIC");
    c.V_OSCAR     = f.required<double>("volt_OSCAR");
    c.V_DELTA     = f.required<double>("volt_DELTA");
    c.V_MAJ       = f.optional<double>("volt_MAJ", 0.0);
    c.V_OUT       = f.optional<double>("volt_OUT", 0.0);
    c.V_ISO_SET   = f.required<double>("volt_ISO_SET");
    c.V_ISO_RESET = f.required<double>("volt_ISO_RESET");
    c.V_ISO_MAGIC = f.required<double>("volt_ISO_MAGIC");
    c.V_ISO_OSCAR = f.required<double>("volt_ISO_OSCAR");

    c.cycle_time       = f.required<double>("second_cycle_time");
    c.reset_cycle_time = (c.memory_type == "PCM") ? f.required<double>("second_reset_cycle_time") : c.cycle_time;
    f.ignore({"second_reset_cycle_time"});
    c.base_step_size   = f.required<double>("second_base_step_size");
    c.max_step_size    = f.required<double>("second_max_step_size");

    // Dynamic stepping
    c.enable_dynamic_stepping = f.optional<bool>("enable_dynamic_stepping", false);
    if (c.memory_type == "MTJ" && c.enable_dynamic_stepping)
        f.error("enable_dynamic_stepping = true is not supported for memory_type = MTJ");
    c.factor  = f.optional<double>("factor", 1.5);
    c.epsilon = f.optional<double>("epsilon", 1e-6);

    // Memoization
    c.enable_memoization    = f.optional<bool>("enable_memoization", false);
    c.precision             = f.optional<int>("precision", 2);
    c.num_bins_rows         = f.optional<int>("num_bins_rows", 10);
    c.num_bins_iso_cells    = f.optional<int>("num_bins_iso_cells", 10);
    c.num_bins_state        = f.optional<int>("num_bins_state", 10);
    c.memoization_threshold = f.optional<int>("memoization_threshold", 0);

    // Device variation: the CVs are only needed when variation is on
    c.enable_device_variation = f.optional<bool>("enable_device_variation", false);
    c.set_CV   = c.enable_device_variation ? f.required<double>("set_CV")   : f.optional<double>("set_CV", 0.0);
    c.reset_CV = c.enable_device_variation ? f.required<double>("reset_CV") : f.optional<double>("reset_CV", 0.0);

    // Voltage tuning: only needed when column-specific voltages are on
    c.enable_column_specific_voltages = f.optional<bool>("enable_column_specific_voltages", false);
    c.V_LOGIC_V_SET_ratio = c.enable_column_specific_voltages ? f.required<double>("V_LOGIC_V_SET_fraction") : f.optional<double>("V_LOGIC_V_SET_fraction", 1.0);
    c.subarray_size       = c.enable_column_specific_voltages ? f.required<size_t>("subarray_size") : f.optional<size_t>("subarray_size", 0);

    // Yield: interval and operation are only needed when yield calculation is on
    c.enable_calculate_yield = f.optional<bool>("enable_calculate_yield", false);
    c.print_yield_interval   = c.enable_calculate_yield ? f.required<double>("second_print_yield_interval") : -1;
    f.ignore({"second_print_yield_interval"});
    c.operation              = c.enable_calculate_yield ? f.required<string>("operation") : f.optional<string>("operation", "SET");
    c.state_threshold        = f.required<double>("state_threshold");

    // Present in older configs but not used by the simulator
    f.ignore({"verilog_filename", "variation", "variation_SET", "variation_RESET"});

    f.finish();
    return c;
}