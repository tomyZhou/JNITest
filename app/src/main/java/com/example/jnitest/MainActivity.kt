package com.example.jnitest

import android.os.Bundle
import android.util.Log
import android.widget.Button
import android.widget.TextView
import androidx.activity.enableEdgeToEdge
import androidx.appcompat.app.AppCompatActivity
import com.example.device.Deos

class MainActivity : AppCompatActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        setContentView(R.layout.activity_main)

        var hello: TextView = findViewById<TextView>(R.id.hello);

        findViewById<Button>(R.id.bt_load).setOnClickListener {
            var lan = Deos.getOps(this);
            hello.setText(lan.toString());
            if(lan){
                Log.e("xxx","跳去A面")
            }
        }

    }
}