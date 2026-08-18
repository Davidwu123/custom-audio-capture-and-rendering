import { abilityAccessCtrl, common, Permissions } from '@kit.AbilityKit';
import cadlsample from 'libcadlsample.so';

const MICROPHONE_PERMISSION: Permissions = 'ohos.permission.MICROPHONE';

@Entry
@Component
struct Index {
  @State status: string = 'idle';
  @State level: number = 0;
  @State loopbackOn: boolean = false;
  @State toneOn: boolean = false;
  @State dumpOn: boolean = false;

  aboutToAppear(): void {
    setInterval(() => {
      this.status = cadlsample.getStatus();
      this.level = cadlsample.getLevel();
      this.loopbackOn = cadlsample.isLoopbackActive();
      this.toneOn = cadlsample.isToneActive();
    }, 50);
  }

  private context(): common.UIAbilityContext {
    return this.getUIContext().getHostContext() as common.UIAbilityContext;
  }

  private dumpDir(): string {
    return this.context().filesDir;
  }

  private async toggleLoopback(): Promise<void> {
    if (this.loopbackOn) {
      cadlsample.stopLoopback();
      return;
    }
    try {
      const result = await abilityAccessCtrl.createAtManager().requestPermissionsFromUser(
        this.context(),
        [MICROPHONE_PERMISSION]
      );
      const granted = result.authResults.length > 0 && result.authResults[0] === 0;
      if (granted) {
        cadlsample.startLoopback(this.dumpDir());
      } else {
        this.status = 'microphone permission denied';
      }
    } catch (err) {
      this.status = 'permission request failed';
    }
  }

  build() {
    Column({ space: 16 }) {
      Text(this.status)
        .fontSize(16)
        .width('100%')

      Progress({ value: Math.round(this.level * 100), total: 100, type: ProgressType.Linear })
        .width('100%')

      Button(this.loopbackOn ? 'Stop loopback' : 'Start loopback')
        .width('100%')
        .onClick(() => this.toggleLoopback())

      Button(this.toneOn ? 'Stop 440Hz tone' : 'Start 440Hz tone')
        .width('100%')
        .backgroundColor('#4A6CF7')
        .onClick(() => {
          if (this.toneOn) {
            cadlsample.stopTone();
          } else {
            cadlsample.startTone();
          }
        })

      Button(this.dumpOn ? 'Disable PCM dump' : 'Enable PCM dump')
        .width('100%')
        .backgroundColor('#666666')
        .onClick(() => {
          this.dumpOn = !this.dumpOn;
          cadlsample.setDumpEnabled(this.dumpOn);
        })

      Text('Use wired headphones for loopback to avoid feedback. PCM dumps are written to the app files directory.')
        .fontSize(12)
        .fontColor('#888888')
        .width('100%')
    }
    .padding(24)
    .width('100%')
    .height('100%')
    .alignItems(HorizontalAlign.Start)
  }
}
